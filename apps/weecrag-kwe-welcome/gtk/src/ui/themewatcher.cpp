#include "ui/themewatcher.h"

#include "core/palette.h"
#include "core/theme.h"

#include <adwaita.h>
#include <gdkmm/display.h>
#include <gdkmm/rgba.h>
#include <giomm/file.h>
#include <glib.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <gtk/gtk.h>
#include <gtkmm/settings.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace weecrag {
namespace {

constexpr const char* kAppCss = "/com/weecrag/kwe-welcome/style.css";

Glib::RefPtr<Gtk::CssProvider> app_provider;

std::string app_stylesheet() {
  GError* error = nullptr;
  GBytes* bytes = g_resources_lookup_data(kAppCss, G_RESOURCE_LOOKUP_FLAGS_NONE, &error);
  if (bytes == nullptr) {
    if (error != nullptr) {
      g_warning("Could not read KWE Welcome stylesheet: %s", error->message);
      g_error_free(error);
    }
    return {};
  }
  gsize size = 0;
  const auto* data = static_cast<const char*>(g_bytes_get_data(bytes, &size));
  std::string css(data, size);
  g_bytes_unref(bytes);
  return css;
}

std::string user_gtk_dir() {
  return Glib::build_filename(Glib::get_user_config_dir(), "gtk-4.0");
}

bool stylesheet_installed = false;

std::string read_text_file(const std::string& path, std::size_t limit = 256 * 1024) {
  std::ifstream file(path);
  if (!file) {
    return {};
  }
  std::string data;
  char buffer[4096];
  while (file && data.size() < limit) {
    file.read(buffer, static_cast<std::streamsize>(sizeof(buffer)));
    data.append(buffer, static_cast<std::size_t>(file.gcount()));
  }
  if (data.size() > limit) {
    data.resize(limit);
  }
  return data;
}


} // namespace

void installApplicationStylesheet() {
  adw_init();
  if (stylesheet_installed) {
    return;
  }
  auto display = Gdk::Display::get_default();
  if (!display) {
    return;
  }
  app_provider = Gtk::CssProvider::create();
  try {
    const std::string css = palette_css(load_system_palette()) + "\n" +
                            app_stylesheet();
    app_provider->load_from_data(css);
  } catch (const Glib::Error& error) {
    g_warning("Could not load KWE Welcome stylesheet: %s", error.what());
    return;
  }
  Gtk::StyleContext::add_provider_for_display(
      display, app_provider, GTK_STYLE_PROVIDER_PRIORITY_USER + 1);
  stylesheet_installed = true;
}

ThemeWatcher::ThemeWatcher() = default;

ThemeWatcher::~ThemeWatcher() {
  disconnect_signals();
  m_timeout.disconnect();
  for (auto& connection : m_monitor_connections) {
    connection.disconnect();
  }
  for (auto& connection : m_settings_connections) {
    connection.disconnect();
  }
}

void ThemeWatcher::disconnect_signals() {
  if (m_dark_handler != 0) {
    g_signal_handler_disconnect(adw_style_manager_get_default(), m_dark_handler);
    m_dark_handler = 0;
  }
  if (m_accent_handler != 0) {
    g_signal_handler_disconnect(adw_style_manager_get_default(), m_accent_handler);
    m_accent_handler = 0;
  }
}

void ThemeWatcher::set_status_widget(Gtk::Widget* widget) {
  m_status_widget = widget;
  update_dark_class();
}

void ThemeWatcher::install() {
  if (m_installed) {
    return;
  }
  m_installed = true;
  adw_init();
  auto display = Gdk::Display::get_default();
  if (!display) {
    return;
  }

  m_user_provider = Gtk::CssProvider::create();
  Gtk::StyleContext::add_provider_for_display(display, m_user_provider,
                                              GTK_STYLE_PROVIDER_PRIORITY_USER);

  m_mono_provider = Gtk::CssProvider::create();
  Gtk::StyleContext::add_provider_for_display(
      display, m_mono_provider, GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);

  if (auto* manager = adw_style_manager_get_default()) {
    m_dark_handler = g_signal_connect(
        manager, "notify::dark", G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
          static_cast<ThemeWatcher*>(data)->apply_desktop_changes();
        }),
        this);
    m_accent_handler = g_signal_connect(
        manager, "notify::accent-color",
        G_CALLBACK(+[](GObject*, GParamSpec*, gpointer data) {
          static_cast<ThemeWatcher*>(data)->apply_desktop_changes();
        }),
        this);
  }

  try {
    m_interface_settings = Gio::Settings::create("org.gnome.desktop.interface");
  } catch (const Glib::Error&) {
    m_interface_settings.reset();
  }
  if (m_interface_settings) {
    for (const char* key : {"color-scheme", "gtk-theme", "monospace-font-name"}) {
      m_settings_connections.push_back(m_interface_settings->signal_changed(key).connect(
          [this](const Glib::ustring&) { apply_desktop_changes(); }));
    }
  }

  apply_color_scheme_fallback();
  apply_mono_font();
  reload_user_css();
}

void ThemeWatcher::refresh() {
  apply_color_scheme_fallback();
  apply_mono_font();
  reload_user_css();
}

void ThemeWatcher::apply_color_scheme_fallback() {
  auto* manager = adw_style_manager_get_default();
  if (manager == nullptr || m_applying_fallback) {
    return;
  }
  if (adw_style_manager_get_system_supports_color_schemes(manager)) {
    return;
  }
  m_applying_fallback = true;
  bool dark = false;
  bool decided = false;
  if (m_interface_settings) {
    try {
      const std::string scheme = m_interface_settings->get_string("color-scheme");
      if (scheme == "prefer-dark") {
        dark = true;
        decided = true;
      } else if (scheme == "prefer-light") {
        dark = false;
        decided = true;
      }
    } catch (const Glib::Error&) {
    }
  }
  if (!decided) {
    if (auto gtk_settings = Gtk::Settings::get_default()) {
      if (gtk_settings->property_gtk_application_prefer_dark_theme().get_value()) {
        dark = true;
        decided = true;
      } else {
        try {
          const std::string theme = gtk_settings->property_gtk_theme_name().get_value();
          if (theme.find("-dark") != std::string::npos) {
            dark = true;
            decided = true;
          }
        } catch (const Glib::Error&) {
        }
      }
    }
  }
  (void)decided;
  adw_style_manager_set_color_scheme(
      manager, dark ? ADW_COLOR_SCHEME_FORCE_DARK : ADW_COLOR_SCHEME_FORCE_LIGHT);
  m_applying_fallback = false;
}

void ThemeWatcher::apply_mono_font() {
  if (!m_mono_provider) {
    return;
  }
  std::string font_name;
  if (m_interface_settings) {
    try {
      const std::string setting = m_interface_settings->get_string("monospace-font-name");
      font_name = theme::font_family_from_name(setting);
    } catch (const Glib::Error&) {
    }
  }
  if (font_name.empty()) {
    font_name = "Monospace";
  }
  try {
    m_mono_provider->load_from_data(theme::mono_override_css(font_name));
  } catch (const Glib::Error& error) {
    g_warning("Could not apply monospace stylesheet: %s", error.what());
  }
}

void ThemeWatcher::apply_desktop_changes() {
  apply_color_scheme_fallback();
  apply_mono_font();
  reload_user_css();
}

void ThemeWatcher::update_monitors() {
  for (auto& connection : m_monitor_connections) {
    connection.disconnect();
  }
  m_monitor_connections.clear();
  m_monitors.clear();

  std::vector<std::string> dirs{user_gtk_dir()};
  const std::string css_path = Glib::build_filename(user_gtk_dir(), "gtk.css");
  const std::string css = read_text_file(css_path);
  if (!css.empty()) {
    for (const auto& dir : theme::local_css_import_dirs(css, user_gtk_dir())) {
      if (std::find(dirs.begin(), dirs.end(), dir) == dirs.end()) {
        dirs.push_back(dir);
      }
    }
  }

  for (const auto& dir : dirs) {
    if (!g_file_test(dir.c_str(), G_FILE_TEST_IS_DIR)) {
      // Watch the parent while the directory does not exist yet.
      const std::string parent = Glib::path_get_dirname(dir);
      if (parent.empty() || parent == dir ||
          !g_file_test(parent.c_str(), G_FILE_TEST_IS_DIR)) {
        continue;
      }
      try {
        auto file = Gio::File::create_for_path(parent);
        auto monitor = file->monitor_directory(Gio::FileMonitorFlags::WATCH_MOVES);
        m_monitor_connections.push_back(monitor->signal_changed().connect(
            [this](const Glib::RefPtr<Gio::File>&, const Glib::RefPtr<Gio::File>&,
                   Gio::FileMonitor::Event) { schedule_reload(); }));
        m_monitors.push_back(monitor);
      } catch (const Glib::Error&) {
      }
      continue;
    }
    try {
      auto file = Gio::File::create_for_path(dir);
      auto monitor = file->monitor_directory(Gio::FileMonitorFlags::WATCH_MOVES);
      m_monitor_connections.push_back(monitor->signal_changed().connect(
          [this](const Glib::RefPtr<Gio::File>&, const Glib::RefPtr<Gio::File>&,
                 Gio::FileMonitor::Event) { schedule_reload(); }));
      m_monitors.push_back(monitor);
    } catch (const Glib::Error&) {
    }
  }
}

void ThemeWatcher::schedule_reload() {
  m_timeout.disconnect();
  m_timeout = Glib::signal_timeout().connect(
      [this]() {
        apply_desktop_changes();
        return false;
      },
      200);
}

void ThemeWatcher::reload_app_palette() {
  if (!app_provider) {
    return;
  }
  const Palette palette = load_system_palette();
  m_palette_dark = palette.dark;
  try {
    const std::string css = palette_css(palette) + "\n" + app_stylesheet();
    app_provider->load_from_data(css);
  } catch (const Glib::Error& error) {
    g_warning("Could not reload KWE Welcome palette: %s", error.what());
  }
}

void ThemeWatcher::reload_user_css() {
  reload_app_palette();
  if (!m_user_provider) {
    return;
  }
  const std::string path = Glib::build_filename(user_gtk_dir(), "gtk.css");
  try {
    if (g_file_test(path.c_str(), G_FILE_TEST_EXISTS)) {
      m_user_provider->load_from_path(path);
    } else {
      m_user_provider->load_from_data("");
    }
  } catch (const Glib::Error&) {
    // User gtk.css commonly imports files that do not exist. GTK ignores
    // parse errors here; we keep the previous stylesheet.
  }
  update_monitors();
  update_dark_class();
  m_changed.emit();
}

void ThemeWatcher::update_dark_class() {
  if (!m_status_widget) {
    return;
  }
  if (m_palette_dark) {
    m_status_widget->add_css_class("dark");
  } else {
    m_status_widget->remove_css_class("dark");
  }
}

} // namespace weecrag
