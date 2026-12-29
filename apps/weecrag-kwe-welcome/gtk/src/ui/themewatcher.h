#pragma once

#include <giomm/filemonitor.h>
#include <giomm/settings.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/widget.h>
#include <sigc++/signal.h>

#include <memory>
#include <string>
#include <vector>

namespace weecrag {

// Initialises libadwaita and adds the GResource application stylesheet.
void installApplicationStylesheet();

// Reloads the user's gtk.css live, follows desktop dark/accent/monospace
// changes, and applies the .dark class for fixed status colours.
class ThemeWatcher {
public:
  ThemeWatcher();
  ~ThemeWatcher();
  ThemeWatcher(const ThemeWatcher&) = delete;
  ThemeWatcher& operator=(const ThemeWatcher&) = delete;

  void set_status_widget(Gtk::Widget* widget);
  void install();
  void refresh();

  [[nodiscard]] sigc::signal<void()>& signal_changed() { return m_changed; }

private:
  void reload_user_css();
  void schedule_reload();
  void apply_mono_font();
  void apply_color_scheme_fallback();
  void apply_desktop_changes();
  void reload_app_palette();
  void update_monitors();
  void update_dark_class();
  void disconnect_signals();

  Glib::RefPtr<Gtk::CssProvider> m_user_provider;
  Glib::RefPtr<Gtk::CssProvider> m_mono_provider;
  std::vector<Glib::RefPtr<Gio::FileMonitor>> m_monitors;
  std::vector<sigc::connection> m_monitor_connections;
  Glib::RefPtr<Gio::Settings> m_interface_settings;
  std::vector<sigc::connection> m_settings_connections;
  sigc::connection m_timeout;
  sigc::signal<void()> m_changed;
  Gtk::Widget* m_status_widget = nullptr;
  gulong m_dark_handler = 0;
  gulong m_accent_handler = 0;
  bool m_installed = false;
  bool m_applying_fallback = false;
  bool m_palette_dark = true;
};

} // namespace weecrag
