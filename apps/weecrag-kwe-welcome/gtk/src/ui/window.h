#pragma once

#include "core/browser_catalog.h"
#include "core/repo_catalog.h"
#include "core/settings.h"
#include "core/wallpaper_catalog.h"
#include "ui/help_window.h"
#include "ui/themewatcher.h"

#include <giomm/datainputstream.h>
#include <giomm/simpleaction.h>
#include <giomm/simpleactiongroup.h>
#include <giomm/subprocess.h>
#include <glibmm/dispatcher.h>
#include <gtkmm/aboutdialog.h>
#include <gtkmm/applicationwindow.h>
#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/headerbar.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/overlay.h>
#include <gtkmm/revealer.h>
#include <gtkmm/scale.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/stack.h>
#include <gtkmm/textview.h>
#include <gtkmm/togglebutton.h>
#include <sigc++/connection.h>

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace weecrag {

struct WindowOptions {
  bool first_run = false;
  bool probe_installed = true;
};

class Window final : public Gtk::ApplicationWindow {
public:
  explicit Window(const Glib::RefPtr<Gtk::Application>& application,
                  WindowOptions options = {});
  ~Window() override;

  [[nodiscard]] bool first_run() const { return m_first_run; }
  [[nodiscard]] const Settings& settings() const { return m_settings; }
  // Returns false when a privileged operation is still running.
  bool prepare_quit();

protected:
  bool on_close_request() override;

private:
  enum class Page {
    Welcome,
    Tweaks,
    Repositories,
    Update,
    Guide,
    Lgl,
    Browser,
    Wallpapers
  };
  enum class PendingAction {
    None,
    Tweaks,
    Update,
    Lgl,
    Browser,
    Repo,
    Wallpaper
  };

  struct BrowserRow {
    const BrowserEntry* entry = nullptr;
    Gtk::Box* row = nullptr;
    Gtk::Label* installed_chip = nullptr;
    bool available = true;
    bool installed = false;
    bool probed = false;
  };

  struct NavItem {
    Page page = Page::Welcome;
    Gtk::Box* row = nullptr;
    Gtk::Label* group = nullptr;
    std::string haystack;
  };

  struct WallpaperRow {
    const WallpaperSource* source = nullptr;
    Gtk::Label* status_chip = nullptr;
    Gtk::Button* action_button = nullptr;
    bool cloned = false;
    bool probed = false;
  };

  struct RepoRow {
    const RepositoryEntry* entry = nullptr;
    Gtk::Label* status_chip = nullptr;
    Gtk::Button* enable_button = nullptr;
    bool enabled = false;
    bool probed = false;
  };

  void build_actions();
  void build_header();
  void build_sidebar();
  void build_pages();
  void filter_navigation();
  void build_welcome_page();
  void build_tweaks_page();
  void build_repositories_page();
  void build_update_page();
  void build_guide_page();
  void build_lgl_page();
  void build_browser_page();
  void build_wallpapers_page();
  void build_activity_bar();
  void add_guide_card(Gtk::Box& parent, const std::string& heading,
                      const std::string& body);
  Gtk::Box* make_page_head(const std::string& title, const std::string& subtitle,
                           const std::string& icon_name);
  Gtk::Widget* make_icon_badge(const std::string& icon_name);

  void show_page(Page page);
  void update_navigation();
  void update_primary_action();
  void on_primary_action();
  void select_browser(const std::string& browser_id);
  [[nodiscard]] const BrowserEntry* selected_browser() const;
  [[nodiscard]] bool browser_is_installed(const std::string& id) const;

  void confirm_tweaks();
  void confirm_update();
  void install_lgl();
  void open_lgl_loadout();
  void confirm_browser_install();
  void confirm_repository(const RepositoryEntry& repo);
  void start_wallpaper_action(const WallpaperSource& source);
  void set_default_browser(const BrowserEntry& browser);
  bool apply_default_browser(const BrowserEntry& browser, std::string& error);
  void start_helper(PendingAction action, int downloads = 0,
                    const std::string& browser_id = {},
                    const std::string& repo_id = {});

  void start_probe();
  void start_probe_thread();
  void on_probe_ready();
  void apply_probe_results(const std::vector<bool>& results);
  void update_lgl_ui();
  void update_browser_ui();
  void update_repo_ui();
  void update_wallpaper_ui();

  void apply_title_bar(bool system, bool runtime);
  void install_alt_detector(Gtk::Widget& widget);
  void focus_primary_input();
  void show_help();
  void show_about();
  void finish_first_run();

  void set_notice(const std::string& text, const std::string& status,
                  bool sticky = false);
  void clear_notice();
  void append_log(const std::string& line);
  void set_activity_status(const std::string& text);
  void show_activity(bool visible);

  void on_helper_line_ready(const Glib::RefPtr<Gio::AsyncResult>& result);
  void handle_helper_line(const std::string& line);
  void handle_step_event(const std::string& id, const std::string& state,
                         const std::string& message);
  void finish_helper(bool timed_out);

  bool on_alt_pressed(guint keyval, guint keycode, Gdk::ModifierType state);
  void on_alt_released(guint keyval, guint keycode, Gdk::ModifierType state);
  void toggle_menu_with_alt();
  void on_system_title_bar_changed(const Glib::VariantBase& state);

  Settings m_settings;
  WindowOptions m_options;
  ThemeWatcher m_theme;
  std::unique_ptr<HelpWindow> m_help;
  std::unique_ptr<Gtk::AboutDialog> m_about;

  Gtk::HeaderBar m_header;
  Gtk::Box m_header_title;
  Gtk::Box m_logo;
  Gtk::Image m_logo_icon;
  Gtk::Label m_wordmark;
  Gtk::Button m_skip_button;
  Gtk::Button m_primary_button;
  Gtk::MenuButton m_menu_button;
  Gtk::Box m_content;
  Gtk::Box m_workspace;
  Gtk::Box m_sidebar;
  Gtk::SearchEntry m_search;
  Gtk::Box m_nav_list;
  Gtk::Label m_nav_setup_label;
  Gtk::Label m_nav_apps_label;
  Gtk::Label m_nav_empty;
  std::vector<NavItem> m_nav_items;
  Gtk::Overlay m_overlay;
  Gtk::ScrolledWindow m_scroller;
  Gtk::Stack m_stack;
  Gtk::Revealer m_notice_revealer;
  Gtk::Label m_notice;
  Gtk::Revealer m_activity_revealer;
  Gtk::Box m_activity_box;
  Gtk::Label m_progress_status;
  Gtk::Button m_activity_close;
  Gtk::TextView m_log_view;

  Gtk::Label m_download_state;
  Gtk::Scale m_downloads;
  Gtk::Label m_downloads_value;
  Gtk::Label m_lgl_chip;
  std::vector<BrowserRow> m_browser_rows;
  std::vector<WallpaperRow> m_wallpaper_rows;
  std::vector<RepoRow> m_repo_rows;
  std::string m_selected_browser;

  Glib::RefPtr<Gio::SimpleActionGroup> m_actions;
  Glib::RefPtr<Gio::SimpleAction> m_title_action;
  Page m_page = Page::Welcome;
  PendingAction m_pending_action = PendingAction::None;
  std::string m_pending_browser_id;
  std::string m_pending_repo_id;
  std::string m_pending_wallpaper_id;
  bool m_pending_wallpaper_update = false;
  bool m_first_run = false;
  bool m_busy = false;
  bool m_lgl_installed = false;
  bool m_lgl_probed = false;
  bool m_flatpak_available = false;
  int m_initial_downloads = 3;
  int m_pending_downloads = 3;
  bool m_pending_dnf_config = false;
  bool m_helper_done = false;
  bool m_helper_done_ok = false;
  bool m_helper_timed_out = false;
  std::vector<std::string> m_log_lines;

  sigc::connection m_notice_timeout;
  sigc::connection m_apply_timeout;
  Glib::RefPtr<Gio::Subprocess> m_apply_process;
  Glib::RefPtr<Gio::DataInputStream> m_apply_stdout;
  Glib::RefPtr<Gio::Cancellable> m_apply_cancellable;

  Glib::Dispatcher m_probe_dispatcher;
  std::mutex m_probe_mutex;
  std::vector<bool> m_probe_results;
  std::thread m_probe_thread;
  std::atomic<bool> m_probe_cancel{false};
  bool m_probe_running = false;
  bool m_probe_thread_started = false;

  bool m_system_title_bar = false;
  bool m_alt_pressed = false;
};

} // namespace weecrag
