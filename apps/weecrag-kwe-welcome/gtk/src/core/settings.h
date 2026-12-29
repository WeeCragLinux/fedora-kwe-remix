#pragma once

#include <glibmm/keyfile.h>

#include <string>

namespace weecrag {

// Typed user preferences backed by $XDG_CONFIG_HOME/weecrag-kwe-welcome/settings.ini.
// Missing, unreadable or malformed values fall back to defaults. Every setter
// saves immediately and a failed save never interrupts the user.
class Settings {
public:
  explicit Settings(std::string path = {});
  ~Settings() = default;

  [[nodiscard]] const std::string& path() const { return m_path; }

  [[nodiscard]] bool system_title_bar() const;
  void set_system_title_bar(bool value);

  [[nodiscard]] bool welcome_completed() const;
  void set_welcome_completed(bool value);

  bool save();

  static std::string default_path();
  std::string default_directory() const;

private:
  void load();
  void ensure_loaded();
  bool ensure_private_dir(const std::string& directory) const;

  std::string m_path;
  Glib::RefPtr<Glib::KeyFile> m_file;
  bool m_loaded = false;
};

} // namespace weecrag
