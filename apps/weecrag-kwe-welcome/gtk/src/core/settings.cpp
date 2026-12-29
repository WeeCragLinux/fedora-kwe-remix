#include "core/settings.h"

#include <glib.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include <cerrno>
#include <cstring>
#include <sys/stat.h>

namespace weecrag {
namespace {

constexpr goffset kMaxSettingsBytes = 64 * 1024;

} // namespace

Settings::Settings(std::string path)
    : m_path(path.empty() ? default_path() : std::move(path)),
      m_file(Glib::KeyFile::create()) {
  load();
}

std::string Settings::default_path() {
  return Glib::build_filename(Glib::get_user_config_dir(), "weecrag-kwe-welcome",
                              "settings.ini");
}

std::string Settings::default_directory() const {
  return Glib::path_get_dirname(m_path);
}

void Settings::ensure_loaded() {
  if (!m_loaded) {
    load();
  }
}

void Settings::load() {
  m_loaded = true;
  if (!g_file_test(m_path.c_str(), G_FILE_TEST_EXISTS)) {
    return;
  }
  struct stat info {};
  if (::stat(m_path.c_str(), &info) != 0 || !S_ISREG(info.st_mode) ||
      info.st_size < 0 || info.st_size > kMaxSettingsBytes) {
    return;
  }
  try {
    m_file->load_from_file(m_path);
  } catch (const Glib::Error&) {
    m_file = Glib::KeyFile::create();
  }
}

bool Settings::system_title_bar() const {
  try {
    return m_file->get_boolean("window", "systemTitleBar");
  } catch (const Glib::Error&) {
    return false;
  }
}

void Settings::set_system_title_bar(bool value) {
  ensure_loaded();
  m_file->set_boolean("window", "systemTitleBar", value);
  save();
}

bool Settings::welcome_completed() const {
  try {
    return m_file->get_boolean("welcome", "completed");
  } catch (const Glib::Error&) {
    return false;
  }
}

void Settings::set_welcome_completed(bool value) {
  ensure_loaded();
  m_file->set_boolean("welcome", "completed", value);
  save();
}

bool Settings::ensure_private_dir(const std::string& directory) const {
  if (directory.empty()) {
    return false;
  }
  if (g_mkdir_with_parents(directory.c_str(), 0700) != 0 && errno != EEXIST) {
    return false;
  }
  return ::chmod(directory.c_str(), 0700) == 0;
}

bool Settings::save() {
  if (!ensure_private_dir(default_directory())) {
    return false;
  }
  try {
    const std::string data = m_file->to_data();
    if (!g_file_set_contents(m_path.c_str(), data.data(),
                             static_cast<gssize>(data.size()), nullptr)) {
      return false;
    }
  } catch (const Glib::Error&) {
    return false;
  }
  ::chmod(m_path.c_str(), 0600);
  return true;
}

} // namespace weecrag
