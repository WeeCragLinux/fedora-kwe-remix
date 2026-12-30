#include "ui/window.h"

#include "core/browser_catalog.h"
#include "core/dnf_config.h"
#include "core/helper_args.h"
#include "core/theme.h"

#include <gdkmm/texture.h>
#include <giomm/desktopappinfo.h>
#include <giomm/file.h>
#include <giomm/menu.h>
#include <giomm/simpleactiongroup.h>
#include <glib.h>
#include <glib/gstdio.h>
#include <glibmm/main.h>
#include <glibmm/markup.h>
#include <glibmm/miscutils.h>
#include <gtkmm/alertdialog.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/gestureclick.h>
#include <pwd.h>
#include <sys/utsname.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

namespace weecrag {
namespace {

constexpr const char* kDnfConfigPath = "/etc/dnf/dnf.conf";
constexpr const char* kPkexecPath = "/usr/bin/pkexec";
constexpr const char* kHelperPath =
    "/usr/libexec/weecrag-kwe-welcome/weecrag-kwe-welcome-helper";
constexpr const char* kGitPath = "/usr/bin/git";
constexpr const char* kAppIconResource =
    "/com/weecrag/kwe-welcome/icons/weecrag-kwe-welcome.png";
constexpr const char* kLglIconResource =
    "/com/weecrag/kwe-welcome/icons/weecrag-system-loadout.png";
constexpr guint kHelperTimeoutSeconds = 3600;

bool executable_exists(const std::string& path) {
  return g_file_test(path.c_str(), G_FILE_TEST_IS_EXECUTABLE);
}

std::string lower_ascii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return value;
}

std::string wallpaper_root_dir() {
  const char* pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
  const std::string base =
      (pictures != nullptr && pictures[0] != '\0')
          ? pictures
          : Glib::build_filename(Glib::get_home_dir(), "Pictures");
  return Glib::build_filename(base, "Wallpapers");
}

std::string wallpaper_destination(const WallpaperSource& source) {
  return Glib::build_filename(wallpaper_root_dir(), source.folder);
}

bool directory_is_git_repo(const std::string& path) {
  const std::string git_path = Glib::build_filename(path, ".git");
  return g_file_test(git_path.c_str(), G_FILE_TEST_EXISTS);
}

Gtk::Box* make_clickable_row(const std::string& css_class,
                             std::function<void()> on_activate) {
  auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
  row->add_css_class(css_class);
  row->set_hexpand(true);
  row->set_halign(Gtk::Align::FILL);
  row->set_focusable(true);
  auto click = Gtk::GestureClick::create();
  click->set_button(1);
  click->signal_released().connect(
      [row, on_activate = std::move(on_activate)](int, double, double) {
        row->grab_focus();
        on_activate();
      });
  row->add_controller(click);
  auto key = Gtk::EventControllerKey::create();
  key->signal_key_pressed().connect(
      [on_activate](guint keyval, guint, Gdk::ModifierType) {
        if (keyval == GDK_KEY_Return || keyval == GDK_KEY_KP_Enter ||
            keyval == GDK_KEY_space) {
          on_activate();
          return true;
        }
        return false;
      },
      false);
  row->add_controller(key);
  return row;
}

std::string get_display_name() {
  const auto* pw = ::getpwuid(::getuid());
  if (pw == nullptr) {
    return "there";
  }
  if (pw->pw_gecos != nullptr) {
    std::string gecos = pw->pw_gecos;
    const auto comma = gecos.find(',');
    if (comma != std::string::npos) {
      gecos.resize(comma);
    }
    if (!gecos.empty()) {
      return gecos;
    }
  }
  if (pw->pw_name != nullptr && pw->pw_name[0] != '\0') {
    return pw->pw_name;
  }
  return "there";
}

bool command_succeeds(const std::vector<std::string>& argv) {
  try {
    auto subprocess = Gio::Subprocess::create(
        argv, Gio::Subprocess::Flags::STDOUT_SILENCE |
                  Gio::Subprocess::Flags::STDERR_SILENCE);
    if (!subprocess) {
      return false;
    }
    subprocess->wait();
    return subprocess->get_if_exited() && subprocess->get_exit_status() == 0;
  } catch (const Glib::Error&) {
    return false;
  }
}

std::string join(const std::vector<std::string>& items, const std::string& separator) {
  std::string output;
  for (const auto& item : items) {
    if (!output.empty()) {
      output += separator;
    }
    output += item;
  }
  return output;
}

void show_confirm(Gtk::Window& parent, const std::string& heading,
                  const std::string& detail, const std::string& action_label,
                  std::function<void()> on_confirm) {
  auto dialog = Gtk::AlertDialog::create();
  dialog->set_message(heading);
  dialog->set_detail(detail);
  dialog->set_buttons({"Cancel", action_label});
  dialog->set_cancel_button(0);
  dialog->set_default_button(1);
  dialog->choose(parent,
                 [dialog, on_confirm = std::move(on_confirm)](
                     const Glib::RefPtr<Gio::AsyncResult>& result) {
                   int choice = -1;
                   try {
                     choice = dialog->choose_finish(result);
                   } catch (const Glib::Error&) {
                     choice = -1;
                   }
                   if (choice == 1 && on_confirm) {
                     on_confirm();
                   }
                 });
}

} // namespace

Window::Window(const Glib::RefPtr<Gtk::Application>& application,
               WindowOptions options)
    : Gtk::ApplicationWindow(application),
      m_options(options),
      m_first_run(options.first_run) {
  set_title("KWE Welcome");
  set_decorated(false);
  set_size_request(720, 540);
  set_hide_on_close(false);

  m_flatpak_available = executable_exists("/usr/bin/flatpak");
  m_initial_downloads = read_dnf_max_parallel_downloads(kDnfConfigPath);
  m_pending_downloads = m_initial_downloads;

  m_probe_dispatcher.connect(sigc::mem_fun(*this, &Window::on_probe_ready));

  build_actions();
  build_header();
  build_sidebar();
  build_pages();
  build_activity_bar();

  auto* topbar = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
  topbar->add_css_class("wc-topbar");
  topbar->set_hexpand(true);
  topbar->set_halign(Gtk::Align::FILL);
  auto* topbar_spacer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
  topbar_spacer->set_hexpand(true);
  topbar->append(*topbar_spacer);
  topbar->append(m_primary_button);

  auto* right_pane = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  right_pane->add_css_class("wc-content-pane");
  right_pane->set_hexpand(true);
  right_pane->set_vexpand(true);
  right_pane->append(*topbar);
  right_pane->append(m_scroller);

  m_workspace.set_orientation(Gtk::Orientation::HORIZONTAL);
  m_workspace.set_spacing(0);
  m_workspace.set_hexpand(true);
  m_workspace.set_vexpand(true);
  m_workspace.add_css_class("wc-workspace");
  m_workspace.append(m_sidebar);
  m_workspace.append(*right_pane);

  m_content.set_orientation(Gtk::Orientation::VERTICAL);
  m_content.set_hexpand(true);
  m_content.set_vexpand(true);
  m_content.set_halign(Gtk::Align::FILL);
  m_content.set_valign(Gtk::Align::FILL);
  m_content.add_css_class("wc-root");
  m_content.append(m_workspace);
  m_overlay.add_css_class("wc-root");
  m_overlay.set_child(m_content);
  m_overlay.add_overlay(m_activity_revealer);
  m_overlay.add_overlay(m_notice_revealer);
  set_child(m_overlay);

  m_system_title_bar = false;
  set_size_request(760, 540);
  set_default_size(1000, 760);

  m_theme.set_status_widget(static_cast<Gtk::Widget*>(this));
  m_theme.install();

  install_alt_detector(*this);
  if (auto* popover = m_menu_button.get_popover()) {
    install_alt_detector(*popover);
  }

  show_page(Page::Welcome);
  Glib::signal_idle().connect_once([this] { gtk_window_set_focus(GTK_WINDOW(gobj()), nullptr); });
  if (m_options.probe_installed) {
    start_probe();
  } else {
    m_lgl_probed = true;
    for (auto& row : m_wallpaper_rows) {
      row.probed = true;
    }
    for (auto& row : m_repo_rows) {
      row.probed = true;
    }
    update_lgl_ui();
    update_browser_ui();
    update_repo_ui();
    update_wallpaper_ui();
  }
  application->set_accel_for_action("win.help", "F1");
  application->set_accel_for_action("win.search", "<Control>f");
}

Window::~Window() {
  m_probe_cancel.store(true);
  if (m_probe_thread.joinable()) {
    m_probe_thread.join();
  }
  if (m_apply_process) {
    m_apply_process->force_exit();
  }
  m_notice_timeout.disconnect();
  m_apply_timeout.disconnect();
}

void Window::build_actions() {
  m_actions = Gio::SimpleActionGroup::create();
  m_actions->add_action("primary", sigc::mem_fun(*this, &Window::on_primary_action));
  m_actions->add_action("skip", [this] {
    if (m_busy) {
      return;
    }
    finish_first_run();
    close();
  });
  m_actions->add_action("help", sigc::mem_fun(*this, &Window::show_help));
  m_actions->add_action("search", [this] {
    if (!m_search.get_visible()) {
      return;
    }
    m_search.grab_focus();
  });
  m_actions->add_action("about", sigc::mem_fun(*this, &Window::show_about));
  m_title_action = Gio::SimpleAction::create_bool("system-title-bar",
                                                  m_settings.system_title_bar());
  m_title_action->signal_change_state().connect(
      sigc::mem_fun(*this, &Window::on_system_title_bar_changed));
  m_actions->add_action(m_title_action);
  insert_action_group("win", m_actions);
}

void Window::build_header() {
  m_skip_button.set_label("Skip");
  m_skip_button.add_css_class("wc-small");
  m_skip_button.set_action_name("win.skip");
  m_skip_button.set_tooltip_text("Skip first-run setup and close");
  m_skip_button.set_visible(m_first_run);

  m_menu_button.set_icon_name("open-menu-symbolic");
  m_menu_button.set_tooltip_text("Main menu");
  m_menu_button.set_primary(true);
  auto menu = Gio::Menu::create();
  auto help_section = Gio::Menu::create();
  help_section->append("Help", "win.help");
  help_section->append("About KWE Welcome", "win.about");
  menu->append_section(help_section);
  auto quit_section = Gio::Menu::create();
  quit_section->append("Quit", "app.quit");
  menu->append_section(quit_section);
  m_menu_button.set_menu_model(menu);

  m_primary_button.add_css_class("wc-primary");
  m_primary_button.add_css_class("suggested-action");
  m_primary_button.set_action_name("win.primary");
  m_primary_button.set_visible(false);
}

void Window::build_sidebar() {
  m_sidebar.set_orientation(Gtk::Orientation::VERTICAL);
  m_sidebar.set_spacing(2);
  m_sidebar.set_size_request(212, -1);
  m_sidebar.set_hexpand(false);
  m_sidebar.set_valign(Gtk::Align::FILL);
  m_sidebar.add_css_class("wc-sidebar");

  m_search.set_placeholder_text("Search settings…");
  m_search.set_size_request(192, -1);
  m_search.set_hexpand(false);
  m_search.add_css_class("wc-sidebar-search");
  m_search.set_tooltip_text("Filter settings (Ctrl+F)");
  m_search.signal_search_changed().connect([this] { filter_navigation(); });
  m_sidebar.append(m_search);

  m_nav_list.set_orientation(Gtk::Orientation::VERTICAL);
  m_nav_list.set_spacing(1);
  m_nav_list.set_vexpand(true);
  m_nav_list.set_valign(Gtk::Align::START);

  auto configure_section = [](Gtk::Label& label, const char* text) {
    label.set_text(text);
    label.add_css_class("wc-sidebar-section");
    label.set_halign(Gtk::Align::START);
  };
  configure_section(m_nav_setup_label, "SETUP");
  configure_section(m_nav_apps_label, "APPS");
  m_nav_list.append(m_nav_setup_label);

  auto add_item = [this](Page page, const std::string& title,
                         const std::string& icon_name,
                         const std::string& keywords, Gtk::Label* group) {
    Gtk::Box* row = make_clickable_row("wc-nav-row",
                                       [this, page] { show_page(page); });
    row->set_tooltip_text("Open " + title);
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name(icon_name);
    icon->set_pixel_size(15);
    icon->add_css_class("wc-nav-icon");
    row->append(*icon);
    auto* label = Gtk::make_managed<Gtk::Label>(title);
    label->set_halign(Gtk::Align::START);
    label->set_hexpand(true);
    label->set_wrap(true);
    label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    row->append(*label);
    m_nav_list.append(*row);
    NavItem item;
    item.page = page;
    item.row = row;
    item.group = group;
    item.haystack = lower_ascii(title + " " + keywords);
    m_nav_items.push_back(item);
  };

  add_item(Page::Tweaks, "Tweaks", "wc-tweaks-symbolic",
           "downloads dnf parallel max_parallel_downloads speed", &m_nav_setup_label);
  add_item(Page::Repositories, "Repositories", "wc-repositories-symbolic",
           "repositories rpm fusion nonfree terra enable third party",
           &m_nav_setup_label);
  add_item(Page::Update, "Update", "wc-update-symbolic",
           "system kwe remixctl update upgrade dnf flatpak", &m_nav_setup_label);
  add_item(Page::Guide, "Updating Guide", "wc-guide-symbolic",
           "guide help documentation versionlock kernel", &m_nav_setup_label);

  m_nav_list.append(m_nav_apps_label);
  add_item(Page::Lgl, "System Loadout", "wc-lgl-symbolic",
           "system loadout kwe apps setup gaming toolkit", &m_nav_apps_label);
  add_item(Page::Browser, "First Browser", "wc-browser-symbolic",
           "browser web default firefox chromium", &m_nav_apps_label);
  add_item(Page::Wallpapers, "Wallpapers", "wc-wallpapers-symbolic",
           "wallpapers backgrounds clone git pictures", &m_nav_apps_label);

  m_nav_empty.set_text("No settings match your search.");
  m_nav_empty.add_css_class("muted");
  m_nav_empty.add_css_class("small");
  m_nav_empty.set_margin_top(12);
  m_nav_empty.set_halign(Gtk::Align::CENTER);
  m_nav_empty.set_wrap(true);
  m_nav_empty.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  m_nav_empty.set_visible(false);
  m_nav_list.append(m_nav_empty);

  m_sidebar.append(m_nav_list);

  auto* footer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
  footer->add_css_class("wc-sidebar-footer");
  footer->set_valign(Gtk::Align::END);
  footer->append(m_skip_button);
  auto* spacer = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 0);
  spacer->set_hexpand(true);
  footer->append(*spacer);
  footer->append(m_menu_button);
  m_sidebar.append(*footer);
}

void Window::filter_navigation() {
  const std::string query =
      lower_ascii(std::string(m_search.get_text().lowercase().c_str()));
  bool any = false;
  bool setup_any = false;
  bool apps_any = false;
  for (auto& item : m_nav_items) {
    const bool match =
        query.empty() || item.haystack.find(query) != std::string::npos;
    item.row->set_visible(match);
    if (!match) {
      continue;
    }
    any = true;
    if (item.group == &m_nav_setup_label) {
      setup_any = true;
    } else if (item.group == &m_nav_apps_label) {
      apps_any = true;
    }
  }
  m_nav_setup_label.set_visible(query.empty() || setup_any);
  m_nav_apps_label.set_visible(query.empty() || apps_any);
  m_nav_empty.set_visible(!any);
}

void Window::build_pages() {
  m_overlay.set_vexpand(true);
  m_overlay.set_hexpand(true);

  m_scroller.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  m_scroller.set_hexpand(true);
  m_scroller.set_vexpand(true);
  m_scroller.add_css_class("wc-content-scroller");

  m_stack.set_transition_type(Gtk::StackTransitionType::CROSSFADE);
  m_stack.set_transition_duration(150);
  m_stack.set_vhomogeneous(false);
  m_stack.set_hexpand(true);
  m_stack.set_vexpand(true);

  build_welcome_page();
  build_tweaks_page();
  build_repositories_page();
  build_update_page();
  build_guide_page();
  build_lgl_page();
  build_browser_page();
  build_wallpapers_page();

  m_scroller.set_child(m_stack);

  m_notice_revealer.set_transition_type(Gtk::RevealerTransitionType::SLIDE_UP);
  m_notice_revealer.set_transition_duration(200);
  m_notice_revealer.set_halign(Gtk::Align::CENTER);
  m_notice_revealer.set_valign(Gtk::Align::END);
  m_notice_revealer.set_margin_bottom(16);
  m_notice_revealer.set_margin_start(24);
  m_notice_revealer.set_margin_end(24);
  m_notice_revealer.set_can_target(false);
  m_notice.set_wrap(true);
  m_notice.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  m_notice.set_max_width_chars(80);
  m_notice.set_justify(Gtk::Justification::CENTER);
  m_notice.add_css_class("wc-notice");
  m_notice_revealer.set_child(m_notice);
  m_notice_revealer.set_reveal_child(false);
}

Gtk::Widget* Window::make_icon_badge(const std::string& icon_name) {
  auto* badge = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  badge->add_css_class("wc-page-icon");
  badge->set_valign(Gtk::Align::CENTER);
  auto* icon = Gtk::make_managed<Gtk::Image>();
  icon->set_from_icon_name(icon_name);
  icon->set_pixel_size(22);
  icon->set_halign(Gtk::Align::CENTER);
  icon->set_valign(Gtk::Align::CENTER);
  badge->append(*icon);
  return badge;
}

Gtk::Box* Window::make_page_head(const std::string& title,
                                 const std::string& subtitle,
                                 const std::string& icon_name) {
  auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 10);
  head->add_css_class("wc-page-head");
  head->set_valign(Gtk::Align::CENTER);
  auto* back = Gtk::make_managed<Gtk::Button>();
  back->set_icon_name("wc-back-symbolic");
  back->add_css_class("wc-back");
  back->set_tooltip_text("Back to Welcome");
  back->set_valign(Gtk::Align::CENTER);
  back->signal_clicked().connect([this] { show_page(Page::Welcome); });
  head->append(*back);
  if (!icon_name.empty()) {
    head->append(*static_cast<Gtk::Box*>(make_icon_badge(icon_name)));
  }
  auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
  text->set_hexpand(true);
  auto* label = Gtk::make_managed<Gtk::Label>(title);
  label->add_css_class("wc-page-title");
  label->set_halign(Gtk::Align::START);
  label->set_wrap(true);
  label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  text->append(*label);
  if (!subtitle.empty()) {
    auto* sub = Gtk::make_managed<Gtk::Label>(subtitle);
    sub->add_css_class("muted");
    sub->add_css_class("small");
    sub->set_halign(Gtk::Align::START);
    sub->set_wrap(true);
    sub->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    text->append(*sub);
  }
  head->append(*text);
  return head;
}

void Window::build_welcome_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");

  auto* hero = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
  hero->add_css_class("wc-card");
  auto* overline = Gtk::make_managed<Gtk::Label>("FEDORA KWEEMIX");
  overline->add_css_class("wc-overline");
  overline->set_halign(Gtk::Align::START);
  hero->append(*overline);
  auto* title = Gtk::make_managed<Gtk::Label>("Welcome to Fedora KWEEMIX");
  title->add_css_class("wc-welcome-title");
  title->set_halign(Gtk::Align::START);
  title->set_wrap(true);
  title->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  hero->append(*title);
  auto* subtitle = Gtk::make_managed<Gtk::Label>(
      "Hello, " + get_display_name() +
      ". This is your first-login setup helper. Choose a section from the "
      "sidebar or below; nothing changes until you confirm an action.");
  subtitle->add_css_class("muted");
  subtitle->set_halign(Gtk::Align::START);
  subtitle->set_wrap(true);
  subtitle->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  hero->append(*subtitle);

  auto* chips = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
  chips->set_margin_top(4);
  struct utsname uts {};
  std::string kernel_release = "unknown";
  bool is_ogc = false;
  if (::uname(&uts) == 0) {
    kernel_release = uts.release;
    is_ogc = kernel_release.find("-ogc") != std::string::npos;
  }
  auto* kernel_chip = Gtk::make_managed<Gtk::Label>();
  kernel_chip->add_css_class("wc-chip");
  kernel_chip->add_css_class(is_ogc ? "positive" : "neutral");
  kernel_chip->set_text(is_ogc ? "OGC KERNEL" : "STOCK KERNEL");
  kernel_chip->set_tooltip_text(kernel_release);
  chips->append(*kernel_chip);
  auto* remix_chip = Gtk::make_managed<Gtk::Label>("FEDORA KWEEMIX");
  remix_chip->add_css_class("wc-chip");
  chips->append(*remix_chip);
  hero->append(*chips);
  page->append(*hero);

  auto add_welcome_row = [this](Gtk::Box& card, const std::string& row_title,
                                const std::string& description,
                                const std::string& icon_name, Page target) {
    Gtk::Box* row = make_clickable_row(
        "wc-option-row", [this, target] { show_page(target); });
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name(icon_name);
    icon->set_pixel_size(20);
    icon->add_css_class("wc-option-icon");
    row->append(*icon);
    auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    text->set_hexpand(true);
    auto* label = Gtk::make_managed<Gtk::Label>(row_title);
    label->add_css_class("wc-option-title");
    label->set_halign(Gtk::Align::START);
    auto* desc = Gtk::make_managed<Gtk::Label>(description);
    desc->add_css_class("muted");
    desc->add_css_class("small");
    desc->set_halign(Gtk::Align::START);
    desc->set_wrap(true);
    desc->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    text->append(*label);
    text->append(*desc);
    row->append(*text);
    auto* chevron = Gtk::make_managed<Gtk::Image>();
    chevron->set_from_icon_name("wc-chevron-right-symbolic");
    chevron->set_pixel_size(16);
    chevron->add_css_class("wc-row-chevron");
    chevron->set_valign(Gtk::Align::CENTER);
    row->append(*chevron);
    card.append(*row);
  };

  auto* setup_card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  setup_card->add_css_class("wc-card");
  setup_card->add_css_class("flush");
  setup_card->set_overflow(Gtk::Overflow::HIDDEN);
  auto* setup_head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  setup_head->add_css_class("wc-card-header");
  auto* setup_title = Gtk::make_managed<Gtk::Label>("Setup");
  setup_title->add_css_class("wc-card-title");
  setup_title->set_halign(Gtk::Align::START);
  setup_head->append(*setup_title);
  setup_card->append(*setup_head);
  add_welcome_row(*setup_card, "Tweaks",
                  "Adjust DNF parallel downloads and system tuning.",
                  "wc-tweaks-symbolic", Page::Tweaks);
  add_welcome_row(*setup_card, "Update",
                  "Update Fedora, Flatpak apps, and published remix updates.",
                  "wc-update-symbolic", Page::Update);
  add_welcome_row(*setup_card, "Updating Guide",
                  "How DNF updates, version locks, and remix updates work.",
                  "wc-guide-symbolic", Page::Guide);
  page->append(*setup_card);

  auto* apps_card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  apps_card->add_css_class("wc-card");
  apps_card->add_css_class("flush");
  apps_card->set_overflow(Gtk::Overflow::HIDDEN);
  auto* apps_head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  apps_head->add_css_class("wc-card-header");
  auto* apps_title = Gtk::make_managed<Gtk::Label>("Apps");
  apps_title->add_css_class("wc-card-title");
  apps_title->set_halign(Gtk::Align::START);
  apps_head->append(*apps_title);
  apps_card->append(*apps_head);
  add_welcome_row(*apps_card, "System Loadout",
                  "Open KWE System Loadout to set up apps and system tools.",
                  "wc-lgl-symbolic", Page::Lgl);
  add_welcome_row(*apps_card, "First Browser",
                  "Choose, install, and set a default web browser.",
                  "wc-browser-symbolic", Page::Browser);
  page->append(*apps_card);

  auto* footer = Gtk::make_managed<Gtk::Label>(
      "You can reopen KWE Welcome from the application menu at any time. "
      "Use Skip or close the window to finish without changing anything.");
  footer->add_css_class("muted");
  footer->add_css_class("small");
  footer->set_halign(Gtk::Align::START);
  footer->set_wrap(true);
  footer->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  page->append(*footer);

  m_stack.add(*page, "welcome");
}

void Window::build_tweaks_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "Tweaks", "Adjust DNF download behavior and system tuning for this install.",
      "wc-tweaks-symbolic"));

  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  card->add_css_class("wc-card");
  auto* label = Gtk::make_managed<Gtk::Label>("Downloads");
  label->add_css_class("wc-card-title");
  label->set_halign(Gtk::Align::START);
  card->append(*label);

  auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 16);
  auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  text->set_hexpand(true);
  auto* title = Gtk::make_managed<Gtk::Label>("Maximum parallel downloads");
  title->add_css_class("row-title");
  title->set_halign(Gtk::Align::START);
  auto* description = Gtk::make_managed<Gtk::Label>(
      "Sets max_parallel_downloads in /etc/dnf/dnf.conf (1–20). Applies to DNF "
      "package installs and updates; Flatpak does not use this setting.");
  description->add_css_class("muted");
  description->add_css_class("small");
  description->set_halign(Gtk::Align::START);
  description->set_wrap(true);
  description->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  text->append(*title);
  text->append(*description);
  row->append(*text);

  auto* control = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  control->set_valign(Gtk::Align::CENTER);
  auto* scale_row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
  m_downloads.set_range(kMinParallelDownloads, kMaxParallelDownloads);
  m_downloads.set_increments(1, 5);
  m_downloads.set_digits(0);
  m_downloads.set_draw_value(false);
  m_downloads.set_value(m_initial_downloads);
  m_downloads.set_hexpand(true);
  m_downloads.set_size_request(190, -1);
  m_downloads.set_valign(Gtk::Align::CENTER);
  m_downloads.set_tooltip_text("Maximum parallel DNF downloads (1–20)");
  m_downloads.signal_value_changed().connect([this] {
    m_downloads_value.set_text(std::to_string(static_cast<int>(m_downloads.get_value())));
    m_downloads_value.queue_draw();
    update_primary_action();
  });
  scale_row->append(m_downloads);
  m_downloads_value.set_text(std::to_string(m_initial_downloads));
  m_downloads_value.add_css_class("wc-value");
  m_downloads_value.set_width_chars(2);
  m_downloads_value.set_xalign(1.0f);
  m_downloads_value.set_yalign(0.5f);
  m_downloads_value.set_hexpand(false);
  m_downloads_value.set_size_request(40, 24);
  m_downloads_value.set_halign(Gtk::Align::END);
  m_downloads_value.set_valign(Gtk::Align::CENTER);
  scale_row->append(m_downloads_value);
  control->append(*scale_row);
  m_download_state.add_css_class("muted");
  m_download_state.add_css_class("small");
  m_download_state.set_hexpand(true);
  m_download_state.set_halign(Gtk::Align::FILL);
  m_download_state.set_xalign(1.0f);
  m_download_state.set_wrap(true);
  m_download_state.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  m_download_state.set_justify(Gtk::Justification::RIGHT);
  row->append(*control);
  card->append(*row);
  card->append(m_download_state);

  auto* note = Gtk::make_managed<Gtk::Label>(
      "Changes are staged on this page. Use Apply above to confirm and apply "
      "them.");
  note->add_css_class("muted");
  note->add_css_class("small");
  note->set_halign(Gtk::Align::START);
  note->set_wrap(true);
  note->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  card->append(*note);
  page->append(*card);

  m_stack.add(*page, "tweaks");
}

void Window::build_repositories_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "Repositories",
      "Enable optional third-party repositories for extra software.",
      "wc-repositories-symbolic"));

  auto* intro = Gtk::make_managed<Gtk::Label>(
      "Enabling a repository installs its official release package and signing "
      "keys. You will authenticate through polkit.");
  intro->add_css_class("muted");
  intro->add_css_class("small");
  intro->set_halign(Gtk::Align::START);
  intro->set_wrap(true);
  intro->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  page->append(*intro);

  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  card->add_css_class("wc-card");
  card->add_css_class("flush");
  card->set_overflow(Gtk::Overflow::HIDDEN);
  auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  head->add_css_class("wc-card-header");
  auto* head_title = Gtk::make_managed<Gtk::Label>("Third-party repositories");
  head_title->add_css_class("wc-card-title");
  head_title->set_halign(Gtk::Align::START);
  head->append(*head_title);
  card->append(*head);

  for (const auto& repo : repository_catalog()) {
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    row->add_css_class("wc-setting-row");
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name("wc-repositories-symbolic");
    icon->set_pixel_size(20);
    icon->add_css_class("wc-option-icon");
    icon->set_valign(Gtk::Align::CENTER);
    row->append(*icon);

    auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    text->set_hexpand(true);
    auto* name = Gtk::make_managed<Gtk::Label>(repo.name);
    name->add_css_class("wc-option-title");
    name->set_halign(Gtk::Align::START);
    auto* desc = Gtk::make_managed<Gtk::Label>(repo.description);
    desc->add_css_class("muted");
    desc->add_css_class("small");
    desc->set_halign(Gtk::Align::START);
    desc->set_wrap(true);
    desc->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    text->append(*name);
    text->append(*desc);
    row->append(*text);

    auto* controls = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    controls->set_valign(Gtk::Align::CENTER);
    auto* chip = Gtk::make_managed<Gtk::Label>("CHECKING");
    chip->add_css_class("wc-chip");
    chip->add_css_class("neutral");
    chip->set_valign(Gtk::Align::CENTER);
    controls->append(*chip);
    auto* button = Gtk::make_managed<Gtk::Button>("Enable");
    button->add_css_class("wc-small");
    button->set_valign(Gtk::Align::CENTER);
    button->set_tooltip_text("Enable " + repo.name);
    const std::string id = repo.id;
    button->signal_clicked().connect([this, id] {
      const RepositoryEntry* entry = find_repository(id);
      if (entry != nullptr) {
        confirm_repository(*entry);
      }
    });
    controls->append(*button);
    row->append(*controls);
    card->append(*row);

    RepoRow repo_row;
    repo_row.entry = &repo;
    repo_row.status_chip = chip;
    repo_row.enable_button = button;
    m_repo_rows.push_back(repo_row);
  }
  page->append(*card);
  update_repo_ui();
  m_stack.add(*page, "repositories");
}

void Window::build_update_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "Update", "Update Fedora, your apps, and published remix updates.",
      "wc-update-symbolic"));

  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 8);
  card->add_css_class("wc-card");
  auto* label = Gtk::make_managed<Gtk::Label>("System update");
  label->add_css_class("wc-card-title");
  label->set_halign(Gtk::Align::START);
  card->append(*label);
  auto* title = Gtk::make_managed<Gtk::Label>("Run a full system update");
  title->add_css_class("row-title");
  title->set_halign(Gtk::Align::START);
  card->append(*title);
  auto* body = Gtk::make_managed<Gtk::Label>(
      "Run System Update executes sudo kwe update (the kwe wrapper for "
      "remixctl update): normal DNF package and app updates, Flatpak updates "
      "when Flatpak is installed, and any remix update published by the remix "
      "maintainer on top.\n\n"
      "Remix-managed packages stay version-locked until a remix update is "
      "published. Stock Fedora kernel packages and user-installed apps update "
      "normally through DNF. No update daemon runs in the background.");
  body->add_css_class("muted");
  body->set_halign(Gtk::Align::START);
  body->set_wrap(true);
  body->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  card->append(*body);
  auto* guide_button = Gtk::make_managed<Gtk::Button>("Read the Updating Guide");
  guide_button->add_css_class("wc-small");
  guide_button->set_halign(Gtk::Align::START);
  guide_button->set_tooltip_text("Open the Updating Guide");
  guide_button->signal_clicked().connect([this] { show_page(Page::Guide); });
  card->append(*guide_button);
  page->append(*card);

  auto* note = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  note->add_css_class("wc-card");
  auto* note_label = Gtk::make_managed<Gtk::Label>("What this means");
  note_label->add_css_class("wc-card-title");
  note_label->set_halign(Gtk::Align::START);
  note->append(*note_label);
  auto* note_body = Gtk::make_managed<Gtk::Label>(
      "Normal dnf upgrade updates Fedora packages, the stock fallback kernel, "
      "and apps you installed (LGL, browsers, Steam, etc.) but never moves "
      "version-locked remix packages. kwe update (the short form of remixctl "
      "update) does everything normal DNF does for updating, plus your "
      "published remix update on top.");
  note_body->add_css_class("muted");
  note_body->set_halign(Gtk::Align::START);
  note_body->set_wrap(true);
  note_body->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  note->append(*note_body);
  page->append(*note);

  m_stack.add(*page, "update");
}

void Window::add_guide_card(Gtk::Box& parent, const std::string& heading,
                            const std::string& body) {
  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
  card->add_css_class("wc-card");
  auto* title = Gtk::make_managed<Gtk::Label>(heading);
  title->add_css_class("wc-card-title");
  title->set_halign(Gtk::Align::START);
  card->append(*title);
  auto* label = Gtk::make_managed<Gtk::Label>(body);
  label->add_css_class("muted");
  label->set_halign(Gtk::Align::START);
  label->set_wrap(true);
  label->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  label->set_selectable(true);
  card->append(*label);
  parent.append(*card);
}

void Window::build_guide_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "Updating Guide", "How normal DNF updates, version locks, and remix updates work.",
      "wc-guide-symbolic"));

  add_guide_card(*page, "Normal DNF updates",
                 "dnf upgrade (or dnf update) updates Fedora packages, "
                 "dependencies, the stock Fedora fallback kernel, and apps you "
                 "installed such as LGL System Loadout, browsers, and Steam. It "
                 "skips version-locked remix packages, so normal DNF never moves "
                 "KineticWE or the OGC kernel.");
  add_guide_card(*page, "kwe update",
                 "kwe update does everything normal DNF does for updating, "
                 "updates Flatpak apps when Flatpak is installed, and then "
                 "applies a remix update on top if the remix maintainer has "
                 "published one.\n\n"
                 "kwe is installed by fedora-kwe-remix-kernel and forwards all "
                 "arguments to /usr/bin/remixctl, so kwe update is the same as "
                 "remixctl update. Run it from the Update tab or with:\n"
                 "sudo kwe update\n\n"
                 "Related commands:\nsudo kwe status\nsudo kwe lock");
  add_guide_card(*page, "Version-locked remix packages",
                 "These packages are pinned to the remix-tested versions and "
                 "can only be moved by kwe update (or remixctl update) after a "
                 "newer remix update is published:\n\n"
                 "Fedora KWEEMIX packages: fedora-kwe-remix-release, "
                 "fedora-kwe-remix-wallpapers, fedora-kwe-remix-desktop, "
                 "fedora-kwe-remix-kernel, fedora-kwe-remix-grub-theme, "
                 "weecrag-kwe-welcome\n"
                 "KineticWE: kineticwe, kineticwe-noctalia, kineticwe-greeter, "
                 "xdg-desktop-portal-kwe\n"
                 "weecrag-system-loadout (if installed)\n"
                 "OGC kernel: kernel-ogc, kernel-ogc-core, kernel-ogc-modules, "
                 "kernel-ogc-devel (if installed)");
  add_guide_card(*page, "How remix updates work",
                 "Only a newer signed remix update published by the maintainer "
                 "on GitHub Releases can change the locked packages, and only "
                 "when kwe update runs. Upstream KineticWE COPR builds do not "
                 "move them automatically.\n\nkwe update (through remixctl "
                 "update) verifies the manifest signature with minisign, checks "
                 "every RPM hash and metadata, installs the verified packages, "
                 "re-applies version locks, and records the applied update. "
                 "Draft releases are not visible until the maintainer publishes "
                 "them.");
  add_guide_card(*page, "Stock kernel and OGC kernel",
                 "Stock Fedora kernel packages update normally through DNF and "
                 "through kwe update. kernel-ogc is a separate package family "
                 "and stays the default GRUB entry through the remix boot "
                 "guard. kwe update never downloads the OGC kernel from an OCI "
                 "artifact.\n\nReboot after kernel, driver, or system library "
                 "updates.");
  add_guide_card(*page, "Other details",
                 "There is no update daemon or automatic background update "
                 "timer. Flatpak updates are skipped when Flatpak is not "
                 "installed. LGL and browsers that you install are normal user "
                 "apps and update through DNF or Flatpak, including through "
                 "kwe update.\n\nUse sudo kwe status (or sudo remixctl status) "
                 "to see the running/default kernel, package families, update "
                 "source, public key, and applied remix update.");

  m_stack.add(*page, "guide");
}

void Window::build_lgl_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "System Loadout",
      "Open KWE System Loadout to set up apps, gaming, and system tools.",
      "wc-lgl-symbolic"));

  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 10);
  card->add_css_class("wc-card");

  auto* top = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
  auto* icon = Gtk::make_managed<Gtk::Image>();
  try {
    icon->set(Gdk::Texture::create_from_resource(kLglIconResource));
  } catch (const Glib::Error&) {
    icon->set_from_icon_name("wc-lgl-symbolic");
  }
  icon->set_pixel_size(64);
  top->append(*icon);

  auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
  text->set_hexpand(true);
  auto* title = Gtk::make_managed<Gtk::Label>("KWE System Loadout");
  title->add_css_class("row-title");
  title->set_halign(Gtk::Align::START);
  auto* desc = Gtk::make_managed<Gtk::Label>(
      "The full app installer and setup wizard for Fedora KWEEMIX. "
      "Installable on demand from the local remix repository.");
  desc->add_css_class("muted");
  desc->set_halign(Gtk::Align::START);
  desc->set_wrap(true);
  desc->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  text->append(*title);
  text->append(*desc);
  auto* chips = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
  auto* source_chip = Gtk::make_managed<Gtk::Label>("LOCAL REMIX REPO");
  source_chip->add_css_class("wc-chip");
  chips->append(*source_chip);
  m_lgl_chip.add_css_class("wc-chip");
  m_lgl_chip.set_text("CHECKING");
  m_lgl_chip.add_css_class("neutral");
  chips->append(m_lgl_chip);
  text->append(*chips);
  top->append(*text);
  card->append(*top);
  page->append(*card);

  auto* info = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
  info->add_css_class("wc-card");
  auto* info_label = Gtk::make_managed<Gtk::Label>("How it works");
  info_label->add_css_class("wc-card-title");
  info_label->set_halign(Gtk::Align::START);
  info->append(*info_label);
  auto* info_body = Gtk::make_managed<Gtk::Label>(
      "Install KWE System Loadout from the local Fedora KWEEMIX repository "
      "with the button above. It is a remix-managed application, so its "
      "updates follow the published remix update model.");
  info_body->add_css_class("muted");
  info_body->set_halign(Gtk::Align::START);
  info_body->set_wrap(true);
  info_body->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  info->append(*info_body);
  page->append(*info);

  m_stack.add(*page, "lgl");
}

void Window::build_browser_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "First Browser", "Choose a browser to install and set as your default.",
      "wc-browser-symbolic"));

  auto* intro = Gtk::make_managed<Gtk::Label>(
      "The browser list and icons are synced from LGL System Loadout 3.0.2-4.");
  intro->add_css_class("muted");
  intro->add_css_class("small");
  intro->set_halign(Gtk::Align::START);
  intro->set_wrap(true);
  intro->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  page->append(*intro);

  const auto& browsers = browser_catalog();
  for (const char* group : {"Chromium-based", "Mozilla-based"}) {
    auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
    card->add_css_class("wc-card");
    card->add_css_class("flush");
    card->set_overflow(Gtk::Overflow::HIDDEN);
    auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
    head->add_css_class("wc-card-header");
    auto* group_label = Gtk::make_managed<Gtk::Label>(group);
    group_label->add_css_class("wc-card-title");
    group_label->set_halign(Gtk::Align::START);
    head->append(*group_label);
    card->append(*head);

    for (const auto& entry : browsers) {
      if (entry.group != group) {
        continue;
      }
      const std::string id = entry.id;
      Gtk::Box* row = make_clickable_row("wc-browser-row", [this, id] {
        if (!m_busy) {
          select_browser(id);
        }
      });
      row->set_tooltip_text("Select " + entry.name);

      auto* icon = Gtk::make_managed<Gtk::Image>();
      try {
        icon->set(Gdk::Texture::create_from_resource(entry.icon_resource));
      } catch (const Glib::Error&) {
        icon->set_from_icon_name("wc-browser-symbolic");
      }
      icon->set_pixel_size(32);
      icon->add_css_class("wc-browser-icon");
      row->append(*icon);

      auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
      text->set_hexpand(true);
      auto* name = Gtk::make_managed<Gtk::Label>(entry.name);
      name->add_css_class("wc-option-title");
      name->set_halign(Gtk::Align::START);
      auto* desc = Gtk::make_managed<Gtk::Label>(entry.description);
      desc->add_css_class("muted");
      desc->add_css_class("small");
      desc->set_halign(Gtk::Align::START);
      desc->set_wrap(true);
      desc->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
      text->append(*name);
      text->append(*desc);
      row->append(*text);

      auto* chips = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 4);
      chips->set_valign(Gtk::Align::CENTER);
      auto* source = Gtk::make_managed<Gtk::Label>(entry.source_label);
      source->add_css_class("wc-chip");
      source->set_halign(Gtk::Align::END);
      chips->append(*source);
      auto* installed = Gtk::make_managed<Gtk::Label>("CHECKING");
      installed->add_css_class("wc-chip");
      installed->add_css_class("neutral");
      installed->set_halign(Gtk::Align::END);
      chips->append(*installed);
      row->append(*chips);
      card->append(*row);

      BrowserRow browser_row;
      browser_row.entry = &entry;
      browser_row.row = row;
      browser_row.installed_chip = installed;
      m_browser_rows.push_back(browser_row);
    }
    page->append(*card);
  }

  auto* note = Gtk::make_managed<Gtk::Label>(
      "Browsers installed here are normal user apps and update through DNF or "
      "Flatpak. The selected browser is set as the default handler for web "
      "links after installation.");
  note->add_css_class("muted");
  note->add_css_class("small");
  note->set_halign(Gtk::Align::START);
  note->set_wrap(true);
  note->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  page->append(*note);

  m_stack.add(*page, "browser");
}

void Window::build_wallpapers_page() {
  auto* page = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 12);
  page->add_css_class("body");
  page->append(*make_page_head(
      "Wallpapers",
      "Clone optional wallpaper collections into your Pictures folder.",
      "wc-wallpapers-symbolic"));

  auto* intro = Gtk::make_managed<Gtk::Label>(
      "Repositories are cloned with git under " + wallpaper_root_dir() +
      ". Cloning and updating run as your user and need no administrator access.");
  intro->add_css_class("muted");
  intro->add_css_class("small");
  intro->set_halign(Gtk::Align::START);
  intro->set_wrap(true);
  intro->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  page->append(*intro);

  auto* card = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  card->add_css_class("wc-card");
  card->add_css_class("flush");
  card->set_overflow(Gtk::Overflow::HIDDEN);
  auto* head = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
  head->add_css_class("wc-card-header");
  auto* head_title = Gtk::make_managed<Gtk::Label>("Wallpaper collections");
  head_title->add_css_class("wc-card-title");
  head_title->set_halign(Gtk::Align::START);
  head->append(*head_title);
  card->append(*head);

  for (const auto& source : wallpaper_catalog()) {
    auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 12);
    row->add_css_class("wc-setting-row");
    auto* icon = Gtk::make_managed<Gtk::Image>();
    icon->set_from_icon_name("wc-wallpapers-symbolic");
    icon->set_pixel_size(20);
    icon->add_css_class("wc-option-icon");
    icon->set_valign(Gtk::Align::CENTER);
    row->append(*icon);

    auto* text = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 2);
    text->set_hexpand(true);
    auto* name = Gtk::make_managed<Gtk::Label>(source.name);
    name->add_css_class("wc-option-title");
    name->set_halign(Gtk::Align::START);
    auto* desc = Gtk::make_managed<Gtk::Label>(source.description);
    desc->add_css_class("muted");
    desc->add_css_class("small");
    desc->set_halign(Gtk::Align::START);
    desc->set_wrap(true);
    desc->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    auto* path = Gtk::make_managed<Gtk::Label>(source.url);
    path->add_css_class("muted");
    path->add_css_class("small");
    path->set_halign(Gtk::Align::START);
    path->set_wrap(true);
    path->set_wrap_mode(Pango::WrapMode::WORD_CHAR);
    path->set_selectable(true);
    text->append(*name);
    text->append(*desc);
    text->append(*path);
    row->append(*text);

    auto* controls = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
    controls->set_valign(Gtk::Align::CENTER);
    auto* chip = Gtk::make_managed<Gtk::Label>("CHECKING");
    chip->add_css_class("wc-chip");
    chip->add_css_class("neutral");
    chip->set_valign(Gtk::Align::CENTER);
    controls->append(*chip);
    auto* button = Gtk::make_managed<Gtk::Button>("Clone");
    button->add_css_class("wc-small");
    button->set_valign(Gtk::Align::CENTER);
    button->set_tooltip_text("Clone " + source.name + " wallpapers");
    const std::string id = source.id;
    button->signal_clicked().connect([this, id] {
      const WallpaperSource* entry = find_wallpaper_source(id);
      if (entry != nullptr) {
        start_wallpaper_action(*entry);
      }
    });
    controls->append(*button);
    row->append(*controls);
    card->append(*row);

    WallpaperRow wallpaper_row;
    wallpaper_row.source = &source;
    wallpaper_row.status_chip = chip;
    wallpaper_row.action_button = button;
    m_wallpaper_rows.push_back(wallpaper_row);
  }
  page->append(*card);
  update_wallpaper_ui();
  m_stack.add(*page, "wallpapers");
}

void Window::build_activity_bar() {
  constexpr int kActivityDrawerHeight = 236;
  m_activity_revealer.set_transition_type(Gtk::RevealerTransitionType::SLIDE_UP);
  m_activity_revealer.set_transition_duration(200);
  m_activity_revealer.set_reveal_child(false);
  m_activity_revealer.set_visible(false);
  m_activity_revealer.set_halign(Gtk::Align::FILL);
  m_activity_revealer.set_valign(Gtk::Align::END);
  m_activity_revealer.set_hexpand(true);

  m_activity_box.set_orientation(Gtk::Orientation::VERTICAL);
  m_activity_box.set_spacing(6);
  m_activity_box.set_size_request(-1, kActivityDrawerHeight);
  m_activity_box.add_css_class("wc-activity");

  auto* status_row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
  m_progress_status.set_halign(Gtk::Align::START);
  m_progress_status.set_hexpand(true);
  m_progress_status.set_wrap(true);
  m_progress_status.set_wrap_mode(Pango::WrapMode::WORD_CHAR);
  m_progress_status.add_css_class("row-title");
  status_row->append(m_progress_status);
  m_activity_close.set_label("Hide");
  m_activity_close.add_css_class("wc-small");
  m_activity_close.set_tooltip_text("Hide the activity log");
  m_activity_close.signal_clicked().connect([this] { show_activity(false); });
  status_row->append(m_activity_close);
  m_activity_box.append(*status_row);

  m_log_view.set_editable(false);
  m_log_view.set_cursor_visible(false);
  m_log_view.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
  m_log_view.add_css_class("wc-progress-log");
  m_log_view.set_vexpand(true);
  auto* log_scroller = Gtk::make_managed<Gtk::ScrolledWindow>();
  log_scroller->set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
  log_scroller->set_min_content_height(90);
  log_scroller->set_child(m_log_view);
  m_activity_box.append(*log_scroller);
  m_activity_revealer.set_child(m_activity_box);
}

void Window::show_activity(bool visible) {
  m_activity_revealer.set_visible(true);
  m_activity_revealer.set_reveal_child(visible);
  // Keep the notice pill above the fixed overlay drawer so it never covers
  // the drawer header controls or the log.
  m_notice_revealer.set_margin_bottom(visible ? 236 + 16 : 16);
}

void Window::set_activity_status(const std::string& text) {
  m_progress_status.set_text(text);
}

void Window::show_page(Page page) {
  m_page = page;
  const char* name = "welcome";
  switch (page) {
    case Page::Welcome: name = "welcome"; break;
    case Page::Tweaks: name = "tweaks"; break;
    case Page::Repositories: name = "repositories"; break;
    case Page::Update: name = "update"; break;
    case Page::Guide: name = "guide"; break;
    case Page::Lgl: name = "lgl"; break;
    case Page::Browser: name = "browser"; break;
    case Page::Wallpapers: name = "wallpapers"; break;
  }
  m_stack.set_visible_child(name);
  if (auto adjustment = m_scroller.get_vadjustment()) {
    adjustment->set_value(0);
  }
  update_navigation();
  update_primary_action();
}

void Window::update_navigation() {
  for (auto& item : m_nav_items) {
    if (item.row == nullptr) {
      continue;
    }
    if (item.page == m_page) {
      item.row->add_css_class("selected");
    } else {
      item.row->remove_css_class("selected");
    }
  }
}

const BrowserEntry* Window::selected_browser() const {
  if (m_selected_browser.empty()) {
    return nullptr;
  }
  return find_browser(m_selected_browser);
}

bool Window::browser_is_installed(const std::string& id) const {
  for (const auto& row : m_browser_rows) {
    if (row.entry != nullptr && row.entry->id == id) {
      return row.installed;
    }
  }
  return false;
}

void Window::select_browser(const std::string& browser_id) {
  if (find_browser(browser_id) == nullptr) {
    return;
  }
  m_selected_browser = browser_id;
  for (auto& row : m_browser_rows) {
    if (row.row == nullptr || row.entry == nullptr) {
      continue;
    }
    if (row.entry->id == browser_id) {
      row.row->add_css_class("selected");
    } else {
      row.row->remove_css_class("selected");
    }
  }
  update_primary_action();
}

void Window::update_primary_action() {
  const int target = static_cast<int>(m_downloads.get_value());
  m_downloads_value.set_text(std::to_string(target));
  m_downloads_value.queue_draw();
  const bool downloads_changed = (target != m_initial_downloads);
  m_download_state.set_text(
      downloads_changed ? ("Current: " + std::to_string(m_initial_downloads) +
                           " → selected: " + std::to_string(target))
                        : ("Current: " + std::to_string(m_initial_downloads) +
                           " (no change)"));

  m_primary_button.set_visible(false);
  m_primary_button.set_sensitive(false);

  switch (m_page) {
    case Page::Welcome:
    case Page::Guide:
    case Page::Repositories:
    case Page::Wallpapers:
      break;
    case Page::Tweaks:
      m_primary_button.set_visible(true);
      m_primary_button.set_label("Apply");
      m_primary_button.set_tooltip_text("Apply the download setting");
      m_primary_button.set_sensitive(!m_busy && downloads_changed);
      break;
    case Page::Update:
      m_primary_button.set_visible(true);
      m_primary_button.set_label("Run Update");
      m_primary_button.set_tooltip_text("Run kwe update");
      m_primary_button.set_sensitive(!m_busy);
      break;
    case Page::Lgl:
      m_primary_button.set_visible(true);
      if (m_lgl_installed) {
        m_primary_button.set_label("Open System Loadout");
        m_primary_button.set_tooltip_text("Open KWE System Loadout");
        m_primary_button.set_sensitive(!m_busy);
      } else {
        m_primary_button.set_label("Install System Loadout");
        m_primary_button.set_tooltip_text("Install KWE System Loadout from the local remix repo");
        m_primary_button.set_sensitive(!m_busy && m_lgl_probed);
      }
      break;
    case Page::Browser: {
      m_primary_button.set_visible(true);
      const BrowserEntry* browser = selected_browser();
      if (browser == nullptr) {
        m_primary_button.set_label("Install Browser");
        m_primary_button.set_tooltip_text("Select a browser first");
        m_primary_button.set_sensitive(false);
      } else if (browser_is_installed(browser->id)) {
        m_primary_button.set_label("Set as Default");
        m_primary_button.set_tooltip_text("Set " + browser->name +
                                          " as the default browser");
        m_primary_button.set_sensitive(!m_busy);
      } else {
        m_primary_button.set_label("Install Browser");
        m_primary_button.set_tooltip_text("Install " + browser->name);
        m_primary_button.set_sensitive(!m_busy);
      }
      break;
    }
  }
}

void Window::on_primary_action() {
  if (m_busy) {
    return;
  }
  switch (m_page) {
    case Page::Tweaks:
      confirm_tweaks();
      break;
    case Page::Update:
      confirm_update();
      break;
    case Page::Lgl:
      if (m_lgl_installed) {
        open_lgl_loadout();
      } else if (m_lgl_probed) {
        install_lgl();
      }
      break;
    case Page::Browser: {
      const BrowserEntry* browser = selected_browser();
      if (browser == nullptr) {
        return;
      }
      if (browser_is_installed(browser->id)) {
        set_default_browser(*browser);
      } else {
        confirm_browser_install();
      }
      break;
    }
    case Page::Welcome:
    case Page::Guide:
    case Page::Repositories:
    case Page::Wallpapers:
      break;
  }
}

void Window::confirm_tweaks() {
  const int target = static_cast<int>(m_downloads.get_value());
  if (target == m_initial_downloads) {
    set_notice("No download setting change to apply.", "neutral");
    return;
  }
  const std::string detail =
      "Set max_parallel_downloads in /etc/dnf/dnf.conf from " +
      std::to_string(m_initial_downloads) + " to " + std::to_string(target) +
      ".\n\nYou will be asked for administrator authentication.";
  show_confirm(*this, "Apply download setting?", detail, "Apply", [this, target] {
    start_helper(PendingAction::Tweaks, target);
  });
}

void Window::confirm_update() {
  const std::string detail =
      "kwe update (the short form of remixctl update) will run normal DNF "
      "package and app updates, Flatpak updates when Flatpak is installed, and "
      "apply any published remix update on top.\n\nRemix-managed packages stay "
      "version-locked unless a remix update has been published.\n\nYou will be "
      "asked for administrator authentication.";
  show_confirm(*this, "Run system update?", detail, "Run Update",
               [this] { start_helper(PendingAction::Update); });
}

void Window::confirm_repository(const RepositoryEntry& repo) {
  const std::string detail =
      "DNF will install the official " + repo.name +
      " release package and signing keys.\n\nYou will be asked for "
      "administrator authentication.";
  const std::string id = repo.id;
  const std::string name = repo.name;
  show_confirm(*this, "Enable " + name + "?", detail, "Enable",
               [this, id] { start_helper(PendingAction::Repo, 0, {}, id); });
}

void Window::install_lgl() {
  const std::string detail =
      "DNF will install weecrag-system-loadout from the local Fedora KWEEMIX "
      "repository.\n\nYou will be asked for administrator authentication.";
  show_confirm(*this, "Install KWE System Loadout?", detail, "Install", [this] {
    start_helper(PendingAction::Lgl);
  });
}

void Window::open_lgl_loadout() {
  auto info = Gio::DesktopAppInfo::create("com.weecrag.system-loadout.desktop");
  if (!info) {
    set_notice("KWE System Loadout is not available in the application menu.",
               "negative");
    return;
  }
  try {
    if (!info->launch(std::vector<Glib::RefPtr<Gio::File>>{})) {
      set_notice("Could not open KWE System Loadout.", "negative");
    }
  } catch (const Glib::Error& error) {
    set_notice(std::string("Could not open KWE System Loadout: ") + error.what(),
               "negative");
  }
}

void Window::confirm_browser_install() {
  const BrowserEntry* browser = selected_browser();
  if (browser == nullptr) {
    return;
  }
  std::string source_text;
  switch (browser->source) {
    case BrowserSource::Fedora:
      source_text = "from the Fedora repositories with DNF";
      break;
    case BrowserSource::VendorRepo:
      source_text = "from the " + browser->source_label + " with DNF";
      break;
    case BrowserSource::Copr:
      source_text = "from the " + browser->copr_project + " COPR repository";
      break;
    case BrowserSource::Flatpak:
      source_text = "from Flathub with Flatpak";
      break;
  }
  const std::string detail =
      browser->name + " will be installed " + source_text +
      ". After installation KWE Welcome will try to set it as the default "
      "browser for web links.\n\nYou will be asked for administrator "
      "authentication.";
  const std::string id = browser->id;
  const std::string name = browser->name;
  show_confirm(*this, "Install " + name + "?", detail, "Install", [this, id] {
    start_helper(PendingAction::Browser, 0, id);
  });
}

bool Window::apply_default_browser(const BrowserEntry& browser,
                                   std::string& error) {
  for (const auto& desktop_id : browser.desktop_ids) {
    try {
      auto info = Gio::DesktopAppInfo::create(desktop_id);
      if (!info) {
        continue;
      }
      for (const char* type : {"x-scheme-handler/http", "x-scheme-handler/https",
                               "text/html", "application/xhtml+xml"}) {
        if (!info->set_as_default_for_type(type)) {
          error = "the desktop environment rejected " + std::string(type);
          return false;
        }
      }
      return true;
    } catch (const Glib::Error& exception) {
      error = exception.what();
    }
  }
  if (error.empty()) {
    error = "no desktop entry found for " + browser.name;
  }
  return false;
}

void Window::set_default_browser(const BrowserEntry& browser) {
  std::string error;
  if (apply_default_browser(browser, error)) {
    set_notice(browser.name + " is now the default browser.", "positive");
  } else {
    set_notice("Could not set " + browser.name + " as the default browser: " +
                   error,
               "negative");
  }
}

void Window::start_helper(PendingAction action, int downloads,
                          const std::string& browser_id,
                          const std::string& repo_id) {
  if (m_busy) {
    return;
  }
  if (!executable_exists(kPkexecPath)) {
    set_notice("pkexec is not installed; changes were not applied.", "negative");
    return;
  }
  if (!executable_exists(kHelperPath)) {
    set_notice("The KWE Welcome helper is not installed; changes were not applied.",
               "negative");
    return;
  }

  std::vector<std::string> helper_args;
  switch (action) {
    case PendingAction::Tweaks:
      helper_args = helper_argv_tweaks(kHelperPath, downloads);
      break;
    case PendingAction::Update:
      helper_args = helper_argv_update(kHelperPath);
      break;
    case PendingAction::Lgl:
      helper_args = helper_argv_install_lgl(kHelperPath);
      break;
    case PendingAction::Browser:
      helper_args = helper_argv_install_browser(kHelperPath, browser_id);
      break;
    case PendingAction::Repo:
      helper_args = helper_argv_enable_repo(kHelperPath, repo_id);
      break;
    case PendingAction::Wallpaper:
    case PendingAction::None:
      return;
  }
  std::vector<std::string> argv{kPkexecPath};
  argv.insert(argv.end(), helper_args.begin(), helper_args.end());

  Glib::RefPtr<Gio::Subprocess> process;
  try {
    process = Gio::Subprocess::create(
        argv, Gio::Subprocess::Flags::STDOUT_PIPE |
                  Gio::Subprocess::Flags::STDERR_MERGE);
  } catch (const Glib::Error& error) {
    set_notice(std::string("Could not start the helper: ") + error.what(),
               "negative");
    return;
  }
  if (!process) {
    set_notice("Could not start the helper.", "negative");
    return;
  }

  m_busy = true;
  m_pending_action = action;
  m_pending_downloads = downloads;
  m_pending_browser_id = browser_id;
  m_pending_repo_id = repo_id;
  m_pending_wallpaper_id.clear();
  m_pending_wallpaper_update = false;
  m_pending_dnf_config = false;
  m_helper_done = false;
  m_helper_done_ok = false;
  m_helper_timed_out = false;
  m_log_lines.clear();
  m_log_view.get_buffer()->set_text("");
  m_activity_close.set_sensitive(false);
  show_activity(true);
  switch (action) {
    case PendingAction::Tweaks:
      set_activity_status("Applying download setting…");
      append_log("Starting privileged helper for DNF download setting…");
      break;
    case PendingAction::Update:
      set_activity_status("Running kwe update…");
      append_log("Starting privileged helper for system update…");
      break;
    case PendingAction::Lgl:
      set_activity_status("Installing LGL System Loadout…");
      append_log("Starting privileged helper to install LGL System Loadout…");
      break;
    case PendingAction::Browser: {
      const BrowserEntry* browser = find_browser(browser_id);
      set_activity_status("Installing " + (browser ? browser->name : browser_id) + "…");
      append_log("Starting privileged helper to install " +
                 (browser ? browser->name : browser_id) + "…");
      break;
    }
    case PendingAction::Repo: {
      const RepositoryEntry* repo = find_repository(repo_id);
      const std::string name = repo ? repo->name : repo_id;
      set_activity_status("Enabling " + name + "…");
      append_log("Starting privileged helper to enable " + name + "…");
      break;
    }
    case PendingAction::Wallpaper:
    case PendingAction::None:
      break;
  }
  m_apply_process = process;
  m_apply_stdout = Gio::DataInputStream::create(process->get_stdout_pipe());
  m_apply_cancellable = Gio::Cancellable::create();
  clear_notice();
  m_downloads.set_sensitive(false);
  m_skip_button.set_sensitive(false);
  for (auto& row : m_browser_rows) {
    if (row.row != nullptr) {
      row.row->set_sensitive(false);
    }
  }
  update_repo_ui();
  update_wallpaper_ui();
  update_primary_action();
  m_apply_timeout.disconnect();
  m_apply_timeout = Glib::signal_timeout().connect_seconds(
      [this] {
        if (m_busy && m_apply_process) {
          m_helper_timed_out = true;
          append_log("Operation timed out.");
          m_apply_process->force_exit();
        }
        return false;
      },
      kHelperTimeoutSeconds);
  m_apply_stdout->read_line_async(
      sigc::mem_fun(*this, &Window::on_helper_line_ready), m_apply_cancellable);
}

void Window::start_wallpaper_action(const WallpaperSource& source) {
  if (m_busy) {
    return;
  }
  if (!executable_exists(kGitPath)) {
    set_notice("git is not installed; wallpapers were not cloned.", "negative",
               true);
    return;
  }
  const std::string root = wallpaper_root_dir();
  const std::string destination = wallpaper_destination(source);
  const bool update = directory_is_git_repo(destination);
  if (!update && g_file_test(destination.c_str(), G_FILE_TEST_EXISTS)) {
    set_notice("Destination already exists and is not a git clone: " +
                   destination,
               "negative", true);
    return;
  }
  if (!update && g_mkdir_with_parents(root.c_str(), 0755) != 0) {
    set_notice("Could not create " + root + ".", "negative", true);
    return;
  }

  std::vector<std::string> argv;
  if (update) {
    argv = {kGitPath, "-C", destination, "pull", "--ff-only"};
  } else {
    argv = {kGitPath, "clone", "--depth", "1", source.url, destination};
  }
  Glib::RefPtr<Gio::Subprocess> process;
  try {
    process = Gio::Subprocess::create(
        argv, Gio::Subprocess::Flags::STDOUT_PIPE |
                  Gio::Subprocess::Flags::STDERR_MERGE);
  } catch (const Glib::Error& error) {
    set_notice(std::string("Could not start git: ") + error.what(), "negative");
    return;
  }
  if (!process) {
    set_notice("Could not start git.", "negative");
    return;
  }

  m_busy = true;
  m_pending_action = PendingAction::Wallpaper;
  m_pending_downloads = 0;
  m_pending_browser_id.clear();
  m_pending_repo_id.clear();
  m_pending_wallpaper_id = source.id;
  m_pending_wallpaper_update = update;
  m_pending_dnf_config = false;
  m_helper_done = false;
  m_helper_done_ok = false;
  m_helper_timed_out = false;
  m_log_lines.clear();
  m_log_view.get_buffer()->set_text("");
  m_activity_close.set_sensitive(false);
  show_activity(true);
  const std::string verb = update ? "Updating" : "Cloning";
  set_activity_status(verb + " " + source.name + " wallpapers…");
  append_log(verb + " " + source.url + " → " + destination + "…");
  m_apply_process = process;
  m_apply_stdout = Gio::DataInputStream::create(process->get_stdout_pipe());
  m_apply_cancellable = Gio::Cancellable::create();
  clear_notice();
  m_downloads.set_sensitive(false);
  m_skip_button.set_sensitive(false);
  for (auto& row : m_browser_rows) {
    if (row.row != nullptr) {
      row.row->set_sensitive(false);
    }
  }
  update_repo_ui();
  update_wallpaper_ui();
  update_primary_action();
  m_apply_timeout.disconnect();
  m_apply_timeout = Glib::signal_timeout().connect_seconds(
      [this] {
        if (m_busy && m_apply_process) {
          m_helper_timed_out = true;
          append_log("Operation timed out.");
          m_apply_process->force_exit();
        }
        return false;
      },
      kHelperTimeoutSeconds);
  m_apply_stdout->read_line_async(
      sigc::mem_fun(*this, &Window::on_helper_line_ready), m_apply_cancellable);
}

void Window::on_helper_line_ready(const Glib::RefPtr<Gio::AsyncResult>& result) {
  if (!m_busy || !m_apply_stdout) {
    return;
  }
  std::string line;
  bool ok = false;
  try {
    ok = m_apply_stdout->read_line_finish(result, line);
  } catch (const Glib::Error&) {
    ok = false;
  }
  if (!ok) {
    finish_helper(m_helper_timed_out);
    return;
  }
  handle_helper_line(line);
  if (m_busy && m_apply_stdout) {
    m_apply_stdout->read_line_async(
        sigc::mem_fun(*this, &Window::on_helper_line_ready), m_apply_cancellable);
  }
}

void Window::handle_helper_line(const std::string& line) {
  if (line.empty()) {
    return;
  }
  if (line == "DONE ok") {
    m_helper_done = true;
    m_helper_done_ok = true;
    append_log(line);
    return;
  }
  if (line == "DONE failed") {
    m_helper_done = true;
    m_helper_done_ok = false;
    append_log(line);
    return;
  }
  if (line.rfind("LOG ", 0) == 0) {
    append_log(line.substr(4));
    return;
  }
  if (line.rfind("STEP ", 0) == 0) {
    std::istringstream stream(line.substr(5));
    std::string id;
    std::string state;
    stream >> id >> state;
    std::string message;
    std::getline(stream, message);
    if (!message.empty() && message.front() == ' ') {
      message.erase(0, 1);
    }
    handle_step_event(id, state, message);
    return;
  }
  append_log(line);
}

void Window::handle_step_event(const std::string& id, const std::string& state,
                               const std::string& message) {
  if (id == "dnf-config") {
    if (state == "ok") {
      m_pending_dnf_config = true;
      set_activity_status("Download setting applied.");
    } else if (state == "failed") {
      set_activity_status("Download setting failed.");
    }
    append_log("[dnf-config] " + state + ": " + message);
    return;
  }
  if (id == "update-system") {
    if (state == "ok") {
      set_activity_status("System update command completed.");
    } else if (state == "failed") {
      set_activity_status("System update failed.");
    }
    append_log("[update] " + state + ": " + message);
    return;
  }
  if (id == "install-loadout") {
    if (state == "ok" || state == "skipped") {
      set_activity_status("KWE System Loadout installed.");
    } else if (state == "failed") {
      set_activity_status("LGL install failed.");
    }
    append_log("[lgl] " + state + ": " + message);
    return;
  }
  if (id.rfind("repo-", 0) == 0) {
    const std::string repo_id = id.substr(5);
    const RepositoryEntry* repo = find_repository(repo_id);
    const std::string name = repo ? repo->name : repo_id;
    if (state == "ok" || state == "skipped") {
      set_activity_status(name + " enabled.");
    } else if (state == "failed") {
      set_activity_status(name + " enable failed.");
    }
    append_log("[" + name + "] " + state + ": " + message);
    return;
  }
  if (id.rfind("browser-", 0) == 0) {
    const std::string browser_id = id.substr(8);
    const BrowserEntry* browser = find_browser(browser_id);
    const std::string name = browser ? browser->name : browser_id;
    if (state == "ok" || state == "skipped") {
      set_activity_status(name + " installed.");
    } else if (state == "failed") {
      set_activity_status(name + " failed.");
    }
    append_log("[" + name + "] " + state + ": " + message);
    return;
  }
  append_log("[" + id + "] " + state + ": " + message);
}

void Window::finish_helper(bool timed_out) {
  if (!m_busy) {
    return;
  }
  m_busy = false;
  m_apply_timeout.disconnect();
  bool exit_ok = false;
  if (m_apply_process) {
    try {
      m_apply_process->wait();
      exit_ok = m_apply_process->get_if_exited() &&
                m_apply_process->get_exit_status() == 0;
    } catch (const Glib::Error&) {
      exit_ok = false;
    }
  }
  const PendingAction action = m_pending_action;
  const std::string browser_id = m_pending_browser_id;
  const std::string repo_id = m_pending_repo_id;
  const std::string wallpaper_id = m_pending_wallpaper_id;
  const bool wallpaper_update = m_pending_wallpaper_update;
  const bool direct_process = action == PendingAction::Wallpaper;
  const bool helper_ran = direct_process || m_helper_done;
  const bool helper_ok =
      direct_process ? (exit_ok && !timed_out)
                     : (m_helper_done && m_helper_done_ok && exit_ok);
  if (action == PendingAction::Tweaks && m_pending_dnf_config) {
    m_initial_downloads = m_pending_downloads;
  }
  m_apply_process.reset();
  m_apply_stdout.reset();
  m_apply_cancellable.reset();
  m_pending_action = PendingAction::None;
  m_pending_repo_id.clear();
  m_pending_wallpaper_id.clear();
  m_pending_wallpaper_update = false;
  m_activity_close.set_sensitive(true);
  m_downloads.set_sensitive(true);
  m_skip_button.set_sensitive(true);
  for (auto& row : m_browser_rows) {
    if (row.row != nullptr) {
      row.row->set_sensitive(true);
    }
  }
  update_repo_ui();
  update_wallpaper_ui();

  if (timed_out) {
    set_activity_status("Timed out.");
    set_notice("The operation timed out. Review the log before retrying.",
               "negative", true);
    append_log("Helper timed out.");
  } else if (!helper_ran) {
    set_activity_status("Not authorized or helper failed to start.");
    set_notice(
        "Authentication was cancelled or the helper did not start. No changes "
        "were made.",
        "negative", true);
  } else if (helper_ok) {
    if (action == PendingAction::Tweaks) {
      set_activity_status("Download setting applied.");
      set_notice("Download setting applied.", "positive");
    } else if (action == PendingAction::Update) {
      set_activity_status("System update complete.");
      set_notice(
          "System update command completed. Reboot if kernel, driver, or system "
          "libraries were updated.",
          "positive", true);
    } else if (action == PendingAction::Lgl) {
      m_lgl_installed = true;
      m_lgl_probed = true;
      update_lgl_ui();
      set_activity_status("KWE System Loadout installed.");
      set_notice("KWE System Loadout installed.", "positive", true);
      if (!m_probe_thread_started) {
        start_probe();
      }
    } else if (action == PendingAction::Browser) {
      for (auto& row : m_browser_rows) {
        if (row.entry != nullptr && row.entry->id == browser_id) {
          row.installed = true;
          row.probed = true;
          update_browser_ui();
        }
      }
      const BrowserEntry* browser = find_browser(browser_id);
      std::string error;
      if (browser != nullptr && apply_default_browser(*browser, error)) {
        set_activity_status(browser->name + " installed and set as default.");
        set_notice(browser->name + " installed and set as the default browser.",
                   "positive", true);
      } else {
        set_activity_status((browser ? browser->name : browser_id) + " installed.");
        set_notice(
            (browser ? browser->name : browser_id) +
                " installed" +
                (error.empty() ? "." :
                                 ", but the default browser could not be set: " +
                                     error),
            browser != nullptr && error.empty() ? "positive" : "negative", true);
      }
      if (!m_probe_thread_started) {
        start_probe();
      }
    } else if (action == PendingAction::Repo) {
      const RepositoryEntry* repo = find_repository(repo_id);
      const std::string name = repo ? repo->name : repo_id;
      for (auto& row : m_repo_rows) {
        if (row.entry != nullptr && row.entry->id == repo_id) {
          row.enabled = true;
          row.probed = true;
        }
      }
      update_repo_ui();
      set_activity_status(name + " enabled.");
      set_notice(name + " enabled. DNF can now use this repository.", "positive",
                 true);
    } else if (action == PendingAction::Wallpaper) {
      const WallpaperSource* source = find_wallpaper_source(wallpaper_id);
      const std::string name = source ? source->name : wallpaper_id;
      for (auto& row : m_wallpaper_rows) {
        if (row.source != nullptr && row.source->id == wallpaper_id) {
          row.cloned = true;
          row.probed = true;
        }
      }
      update_wallpaper_ui();
      if (source != nullptr) {
        if (wallpaper_update) {
          set_activity_status(name + " wallpapers updated.");
          set_notice(name + " wallpapers updated in " +
                         wallpaper_destination(*source) + ".",
                     "positive", true);
        } else {
          set_activity_status(name + " wallpapers cloned.");
          set_notice(name + " wallpapers cloned to " +
                         wallpaper_destination(*source) + ".",
                     "positive", true);
        }
      } else {
        set_activity_status("Wallpaper repository updated.");
      }
    }
  } else {
    set_activity_status("Completed with errors.");
    set_notice("The operation failed — review the log above.", "negative", true);
  }

  update_primary_action();
  if (helper_ran && m_first_run) {
    finish_first_run();
  }
  if (!m_busy) {
    Glib::signal_idle().connect_once([this] { focus_primary_input(); });
  }
}

void Window::append_log(const std::string& line) {
  if (line.empty()) {
    return;
  }
  if (m_log_lines.size() >= 400) {
    m_log_lines.erase(m_log_lines.begin(), m_log_lines.begin() + 40);
  }
  m_log_lines.push_back(line);
  m_log_view.get_buffer()->set_text(join(m_log_lines, "\n"));
  auto end = m_log_view.get_buffer()->end();
  m_log_view.get_buffer()->place_cursor(end);
  m_log_view.scroll_to(end);
}

void Window::start_probe() {
  if (m_probe_thread_started) {
    return;
  }
  m_probe_thread_started = true;
  m_probe_cancel.store(false);
  m_probe_thread = std::thread([this] { start_probe_thread(); });
}

void Window::start_probe_thread() {
  const auto& browsers = browser_catalog();
  const auto& wallpapers = wallpaper_catalog();
  const auto& repos = repository_catalog();
  const std::size_t wallpaper_offset = 1 + browsers.size();
  const std::size_t repo_offset = wallpaper_offset + wallpapers.size();
  std::vector<bool> results(repo_offset + repos.size(), false);
  if (!m_probe_cancel.load()) {
    if (executable_exists("/usr/bin/timeout") && executable_exists("/usr/bin/rpm")) {
      results[0] = command_succeeds({"/usr/bin/timeout", "4s", "/usr/bin/rpm", "-q",
                                     "--quiet", "weecrag-system-loadout"});
    }
  }
  for (std::size_t index = 0; index < browsers.size(); ++index) {
    if (m_probe_cancel.load()) {
      break;
    }
    const auto& browser = browsers[index];
    if (browser.source == BrowserSource::Flatpak) {
      if (executable_exists("/usr/bin/timeout") &&
          executable_exists("/usr/bin/flatpak")) {
        results[index + 1] = command_succeeds(
            {"/usr/bin/timeout", "4s", "/usr/bin/flatpak", "info", "--system",
             browser.package});
      }
    } else if (executable_exists("/usr/bin/timeout") &&
               executable_exists("/usr/bin/rpm")) {
      results[index + 1] = command_succeeds({"/usr/bin/timeout", "4s", "/usr/bin/rpm",
                                             "-q", "--quiet", browser.package});
    }
  }
  for (std::size_t index = 0; index < wallpapers.size(); ++index) {
    if (m_probe_cancel.load()) {
      break;
    }
    results[wallpaper_offset + index] =
        directory_is_git_repo(wallpaper_destination(wallpapers[index]));
  }
  for (std::size_t index = 0; index < repos.size(); ++index) {
    if (m_probe_cancel.load()) {
      break;
    }
    if (executable_exists("/usr/bin/timeout") && executable_exists("/usr/bin/rpm")) {
      results[repo_offset + index] = command_succeeds(
          {"/usr/bin/timeout", "4s", "/usr/bin/rpm", "-q", "--quiet",
           repos[index].package});
    }
  }
  {
    std::lock_guard<std::mutex> lock(m_probe_mutex);
    m_probe_results = std::move(results);
  }
  m_probe_dispatcher.emit();
}

void Window::on_probe_ready() {
  std::vector<bool> results;
  {
    std::lock_guard<std::mutex> lock(m_probe_mutex);
    results = m_probe_results;
  }
  if (m_probe_thread.joinable()) {
    m_probe_thread.join();
  }
  m_probe_thread_started = false;
  apply_probe_results(results);
}

void Window::apply_probe_results(const std::vector<bool>& results) {
  if (results.empty()) {
    return;
  }
  m_lgl_installed = results[0];
  m_lgl_probed = true;
  update_lgl_ui();
  for (std::size_t index = 0; index < m_browser_rows.size(); ++index) {
    if (index + 1 < results.size()) {
      m_browser_rows[index].installed = results[index + 1];
      m_browser_rows[index].probed = true;
    }
  }
  const std::size_t wallpaper_offset = 1 + browser_catalog().size();
  const std::size_t repo_offset =
      wallpaper_offset + wallpaper_catalog().size();
  for (std::size_t index = 0; index < m_wallpaper_rows.size(); ++index) {
    if (wallpaper_offset + index < results.size()) {
      m_wallpaper_rows[index].cloned = results[wallpaper_offset + index];
      m_wallpaper_rows[index].probed = true;
    }
  }
  for (std::size_t index = 0; index < m_repo_rows.size(); ++index) {
    if (repo_offset + index < results.size()) {
      m_repo_rows[index].enabled = results[repo_offset + index];
      m_repo_rows[index].probed = true;
    }
  }
  update_browser_ui();
  update_repo_ui();
  update_wallpaper_ui();
  update_primary_action();
}

void Window::update_lgl_ui() {
  m_lgl_chip.remove_css_class("positive");
  m_lgl_chip.remove_css_class("neutral");
  m_lgl_chip.remove_css_class("negative");
  if (!m_lgl_probed) {
    m_lgl_chip.set_text("CHECKING");
    m_lgl_chip.add_css_class("neutral");
  } else if (m_lgl_installed) {
    m_lgl_chip.set_text("INSTALLED");
    m_lgl_chip.add_css_class("positive");
  } else {
    m_lgl_chip.set_text("NOT INSTALLED");
    m_lgl_chip.add_css_class("neutral");
  }
}

void Window::update_browser_ui() {
  for (auto& row : m_browser_rows) {
    if (row.installed_chip == nullptr) {
      continue;
    }
    row.installed_chip->remove_css_class("positive");
    row.installed_chip->remove_css_class("neutral");
    row.installed_chip->remove_css_class("negative");
    if (!row.probed) {
      row.installed_chip->set_text("CHECKING");
      row.installed_chip->add_css_class("neutral");
    } else if (row.installed) {
      row.installed_chip->set_text("INSTALLED");
      row.installed_chip->add_css_class("positive");
    } else {
      row.installed_chip->set_text("NOT INSTALLED");
      row.installed_chip->add_css_class("neutral");
    }
  }
}

void Window::update_repo_ui() {
  for (auto& row : m_repo_rows) {
    if (row.status_chip == nullptr || row.entry == nullptr) {
      continue;
    }
    row.status_chip->remove_css_class("positive");
    row.status_chip->remove_css_class("neutral");
    row.status_chip->remove_css_class("negative");
    bool waiting = false;
    if (m_busy && m_pending_action == PendingAction::Repo &&
        m_pending_repo_id == row.entry->id) {
      waiting = true;
      row.status_chip->set_text("ENABLING…");
      row.status_chip->add_css_class("neutral");
    } else if (!row.probed) {
      row.status_chip->set_text("CHECKING");
      row.status_chip->add_css_class("neutral");
    } else if (row.enabled) {
      row.status_chip->set_text("ENABLED");
      row.status_chip->add_css_class("positive");
    } else {
      row.status_chip->set_text("NOT ENABLED");
      row.status_chip->add_css_class("neutral");
    }
    if (row.enable_button != nullptr) {
      row.enable_button->set_label(row.enabled ? "Enabled" : "Enable");
      row.enable_button->set_sensitive(!m_busy && row.probed && !row.enabled &&
                                       !waiting);
    }
  }
}

void Window::update_wallpaper_ui() {
  for (auto& row : m_wallpaper_rows) {
    if (row.status_chip == nullptr || row.source == nullptr) {
      continue;
    }
    row.status_chip->remove_css_class("positive");
    row.status_chip->remove_css_class("neutral");
    row.status_chip->remove_css_class("negative");
    const bool working = m_busy && m_pending_action == PendingAction::Wallpaper &&
                         m_pending_wallpaper_id == row.source->id;
    if (working) {
      row.status_chip->set_text(m_pending_wallpaper_update ? "UPDATING…"
                                                           : "CLONING…");
      row.status_chip->add_css_class("neutral");
    } else if (!row.probed) {
      row.status_chip->set_text("CHECKING");
      row.status_chip->add_css_class("neutral");
    } else if (row.cloned) {
      row.status_chip->set_text("CLONED");
      row.status_chip->add_css_class("positive");
    } else {
      row.status_chip->set_text("NOT CLONED");
      row.status_chip->add_css_class("neutral");
    }
    if (row.action_button != nullptr) {
      row.action_button->set_label(row.cloned ? "Update" : "Clone");
      row.action_button->set_tooltip_text(
          (row.cloned ? "Update " : "Clone ") + row.source->name + " wallpapers");
      row.action_button->set_sensitive(!m_busy && row.probed && !working);
    }
  }
}

void Window::apply_title_bar(bool system, bool runtime) {
  if (!runtime) {
    m_header.set_show_title_buttons(!system);
    if (system) {
      m_content.prepend(m_header);
    } else {
      set_titlebar(m_header);
    }
    m_system_title_bar = system;
    return;
  }
  if (system == m_system_title_bar) {
    return;
  }
  auto app = get_application();
  if (app) {
    app->hold();
  }
  set_visible(false);
  Gtk::Widget::unrealize();
  if (system) {
    unset_titlebar();
    m_header.set_show_title_buttons(false);
    m_content.prepend(m_header);
  } else {
    m_content.remove(m_header);
    m_header.set_show_title_buttons(true);
    set_titlebar(m_header);
  }
  m_header.set_visible(true);
  m_content.set_visible(true);
  m_system_title_bar = system;
  m_settings.set_system_title_bar(system);
  set_application(app);
  present();
  focus_primary_input();
  if (app) {
    app->release();
  }
}

void Window::focus_primary_input() {
  if (m_page == Page::Tweaks) {
    m_downloads.grab_focus();
    return;
  }
  if (m_primary_button.get_visible() && m_primary_button.get_sensitive()) {
    m_primary_button.grab_focus();
    return;
  }
  if (m_search.get_visible()) {
    m_search.grab_focus();
  }
}

void Window::on_system_title_bar_changed(const Glib::VariantBase& state) {
  bool next = m_system_title_bar;
  GVariant* raw = const_cast<GVariant*>(state.gobj());
  if (raw != nullptr && g_variant_is_of_type(raw, G_VARIANT_TYPE_BOOLEAN)) {
    next = g_variant_get_boolean(raw) != FALSE;
  }
  if (next != m_system_title_bar) {
    apply_title_bar(next, true);
  }
  if (m_title_action) {
    m_title_action->set_state(Glib::Variant<bool>::create(m_system_title_bar));
  }
}

void Window::install_alt_detector(Gtk::Widget& widget) {
  auto controller = Gtk::EventControllerKey::create();
  controller->set_propagation_phase(Gtk::PropagationPhase::CAPTURE);
  controller->signal_key_pressed().connect(
      [this](guint keyval, guint keycode, Gdk::ModifierType state) {
        return on_alt_pressed(keyval, keycode, state);
      },
      false);
  controller->signal_key_released().connect(
      [this](guint keyval, guint keycode, Gdk::ModifierType state) {
        on_alt_released(keyval, keycode, state);
      },
      false);
  widget.add_controller(controller);
}

bool Window::on_alt_pressed(guint keyval, guint, Gdk::ModifierType state) {
  if (keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R) {
    const bool other_modifier =
        (state & (Gdk::ModifierType::CONTROL_MASK |
                  Gdk::ModifierType::SHIFT_MASK |
                  Gdk::ModifierType::SUPER_MASK)) !=
        static_cast<Gdk::ModifierType>(0);
    m_alt_pressed = !other_modifier;
  } else {
    m_alt_pressed = false;
  }
  return false;
}

void Window::on_alt_released(guint keyval, guint, Gdk::ModifierType) {
  if (!m_alt_pressed) {
    return;
  }
  if (keyval == GDK_KEY_Alt_L || keyval == GDK_KEY_Alt_R) {
    m_alt_pressed = false;
    toggle_menu_with_alt();
  }
}

void Window::toggle_menu_with_alt() {
  auto* popover = m_menu_button.get_popover();
  const bool open = popover != nullptr && popover->get_visible();
  if (open) {
    m_menu_button.popdown();
    Glib::signal_idle().connect_once([this] { focus_primary_input(); });
  } else {
    m_menu_button.popup();
  }
}

void Window::set_notice(const std::string& text, const std::string& status,
                        bool sticky) {
  m_notice_timeout.disconnect();
  m_notice.remove_css_class("positive");
  m_notice.remove_css_class("neutral");
  m_notice.remove_css_class("negative");
  if (!status.empty()) {
    m_notice.add_css_class(status);
  }
  m_notice.set_text(text);
  m_notice_revealer.set_reveal_child(true);
  if (!sticky) {
    const int seconds = (status == "negative") ? 10 : 5;
    m_notice_timeout = Glib::signal_timeout().connect(
        [this] {
          m_notice_revealer.set_reveal_child(false);
          return false;
        },
        seconds * 1000);
  }
}

void Window::clear_notice() {
  m_notice_timeout.disconnect();
  m_notice_revealer.set_reveal_child(false);
}

void Window::show_help() {
  if (!m_help) {
    m_help = std::make_unique<HelpWindow>(*this);
  }
  m_help->present();
}

void Window::show_about() {
  if (!m_about) {
    m_about = std::make_unique<Gtk::AboutDialog>();
    m_about->set_program_name("KWE Welcome");
    m_about->set_version(WEECRAG_KWE_WELCOME_VERSION);
    m_about->set_comments(
        "A first-login welcome helper for Fedora KWEEMIX with DNF download "
        "tuning, update guidance, KWE System Loadout installation, and first "
        "browser selection.\n\nBuilt with C++20, GTK 4 (gtkmm 4), and "
        "libadwaita.");
    m_about->set_website("https://github.com/WeeCragLinux/fedora-kwe-remix");
    m_about->set_website_label("Project page and issue tracker");
    m_about->set_authors({"WeeCrag"});
    m_about->set_license_type(Gtk::License::MIT_X11);
    try {
      m_about->set_logo(Gdk::Texture::create_from_resource(kAppIconResource));
    } catch (const Glib::Error&) {
      m_about->set_logo_icon_name("weecrag-kwe-welcome");
    }
    m_about->set_transient_for(*this);
    m_about->set_modal(true);
    m_about->set_hide_on_close(true);
  }
  m_about->present();
}

void Window::finish_first_run() {
  if (m_first_run && !m_settings.welcome_completed()) {
    m_settings.set_welcome_completed(true);
  }
}

bool Window::on_close_request() {
  if (m_busy) {
    set_notice("An operation is running — please wait for it to finish.",
               "neutral", true);
    return true;
  }
  finish_first_run();
  return false;
}

bool Window::prepare_quit() {
  if (m_busy) {
    set_notice("An operation is running — please wait for it to finish.",
               "neutral", true);
    return false;
  }
  finish_first_run();
  return true;
}

} // namespace weecrag
