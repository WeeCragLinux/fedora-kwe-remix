#include "core/settings.h"

#include <glib.h>
#include <glib/gstdio.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <sys/stat.h>

namespace {

std::string make_temp_root() {
  gchar* dir = g_dir_make_tmp("weecrag-settings-test-XXXXXX", nullptr);
  g_assert_nonnull(dir);
  std::string path = dir;
  g_free(dir);
  return path;
}

void test_defaults_and_round_trip() {
  const std::string root = make_temp_root();
  const std::string path = root + "/weecrag-kwe-welcome/settings.ini";
  {
    weecrag::Settings settings(path);
    g_assert_false(settings.system_title_bar());
    g_assert_false(settings.welcome_completed());
  }
  {
    weecrag::Settings settings(path);
    settings.set_system_title_bar(true);
    settings.set_welcome_completed(true);
  }
  struct stat dir_info {};
  struct stat file_info {};
  g_assert_cmpint(::stat((root + "/weecrag-kwe-welcome").c_str(), &dir_info), ==, 0);
  g_assert_cmpint(::stat(path.c_str(), &file_info), ==, 0);
  g_assert_cmpint(dir_info.st_mode & 0777, ==, 0700);
  g_assert_cmpint(file_info.st_mode & 0777, ==, 0600);
  {
    weecrag::Settings settings(path);
    g_assert_true(settings.system_title_bar());
    g_assert_true(settings.welcome_completed());
    settings.set_system_title_bar(false);
  }
  {
    weecrag::Settings settings(path);
    g_assert_false(settings.system_title_bar());
    g_assert_true(settings.welcome_completed());
  }
  std::filesystem::remove_all(root);
}

void test_malformed_and_untrusted() {
  const std::string root = make_temp_root();
  const std::string dir = root + "/weecrag-kwe-welcome";
  std::filesystem::create_directories(dir);
  const std::string path = dir + "/settings.ini";
  {
    std::ofstream file(path);
    file << "this is not a key file\n[broken\n";
  }
  weecrag::Settings settings(path);
  g_assert_false(settings.system_title_bar());
  g_assert_false(settings.welcome_completed());
  settings.set_welcome_completed(true);
  weecrag::Settings reloaded(path);
  g_assert_true(reloaded.welcome_completed());

  const std::string huge = dir + "/huge.ini";
  {
    std::ofstream file(huge);
    file << "[welcome]\ncompleted=true\n#";
    for (int i = 0; i < 70000; ++i) {
      file << 'a';
    }
  }
  weecrag::Settings oversized(huge);
  g_assert_false(oversized.welcome_completed());
  std::filesystem::remove_all(root);
}

} // namespace

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  g_test_add_func("/settings/defaults-and-round-trip", test_defaults_and_round_trip);
  g_test_add_func("/settings/malformed-and-untrusted", test_malformed_and_untrusted);
  return g_test_run();
}
