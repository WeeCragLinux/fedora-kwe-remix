#include "core/dnf_config.h"

#include <glib.h>
#include <glib/gstdio.h>

#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/stat.h>

namespace {

std::string make_temp_root() {
  gchar* dir = g_dir_make_tmp("weecrag-dnf-test-XXXXXX", nullptr);
  g_assert_nonnull(dir);
  std::string path = dir;
  g_free(dir);
  return path;
}

std::string read_file(const std::string& path) {
  std::ifstream file(path);
  std::stringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

void test_read_values() {
  using namespace weecrag;
  g_assert_cmpint(read_max_parallel_downloads_text("").value, ==, kDefaultParallelDownloads);
  g_assert_false(read_max_parallel_downloads_text("").present);
  g_assert_cmpint(read_max_parallel_downloads_text("[main]\nmax_parallel_downloads=10\n").value,
                  ==, 10);
  const auto valid = read_max_parallel_downloads_text("[main]\nmax_parallel_downloads = 20\n");
  g_assert_true(valid.present);
  g_assert_true(valid.valid);
  g_assert_cmpint(valid.value, ==, 20);
  const auto zero = read_max_parallel_downloads_text("[main]\nmax_parallel_downloads=0\n");
  g_assert_true(zero.present);
  g_assert_false(zero.valid);
  g_assert_cmpint(zero.value, ==, kDefaultParallelDownloads);
  const auto high = read_max_parallel_downloads_text("[main]\nmax_parallel_downloads=21\n");
  g_assert_false(high.valid);
  const auto text = read_max_parallel_downloads_text("[main]\nmax_parallel_downloads=abc\n");
  g_assert_false(text.valid);
  const auto other = read_max_parallel_downloads_text(
      "[other]\nmax_parallel_downloads=12\n[main]\ngpgcheck=1\n");
  g_assert_false(other.present);
  g_assert_cmpint(other.value, ==, kDefaultParallelDownloads);
}

void test_edit_preserves_content() {
  using namespace weecrag;
  const std::string input =
      "[main]\n"
      "# keep this comment\n"
      "gpgcheck=1\n"
      "max_parallel_downloads=5\n"
      "\n"
      "[other]\n"
      "max_parallel_downloads=99\n";
  const auto edit = set_max_parallel_downloads_text(input, 12);
  g_assert_true(edit.ok);
  g_assert_true(edit.changed);
  g_assert_nonnull(std::strstr(edit.text.c_str(), "# keep this comment"));
  g_assert_nonnull(std::strstr(edit.text.c_str(), "max_parallel_downloads=12"));
  g_assert_nonnull(std::strstr(edit.text.c_str(), "max_parallel_downloads=99"));
  g_assert_nonnull(std::strstr(edit.text.c_str(), "gpgcheck=1"));
  g_assert_cmpint(read_max_parallel_downloads_text(edit.text).value, ==, 12);
  const auto same = set_max_parallel_downloads_text(edit.text, 12);
  g_assert_true(same.ok);
  g_assert_false(same.changed);

  const auto missing = set_max_parallel_downloads_text("[main]\ngpgcheck=1\n", 8);
  g_assert_true(missing.ok);
  g_assert_cmpint(read_max_parallel_downloads_text(missing.text).value, ==, 8);
  g_assert_nonnull(std::strstr(missing.text.c_str(), "[main]\nmax_parallel_downloads=8\ngpgcheck=1"));

  const auto duplicate = set_max_parallel_downloads_text(
      "[main]\nmax_parallel_downloads=5\nfoo=1\nmax_parallel_downloads=7\n", 9);
  g_assert_true(duplicate.ok);
  const std::string& dup_text = duplicate.text;
  const auto first = dup_text.find("max_parallel_downloads=");
  g_assert_true(first != std::string::npos);
  g_assert_true(dup_text.find("max_parallel_downloads=", first + 1) == std::string::npos);
  g_assert_cmpint(read_max_parallel_downloads_text(dup_text).value, ==, 9);
  g_assert_nonnull(std::strstr(dup_text.c_str(), "foo=1"));

  const auto none = set_max_parallel_downloads_text("# only comment\n[other]\nx=1\n", 6);
  g_assert_true(none.ok);
  g_assert_cmpint(read_max_parallel_downloads_text(none.text).value, ==, 6);
  g_assert_nonnull(std::strstr(none.text.c_str(), "# only comment"));

  g_assert_false(set_max_parallel_downloads_text(input, 0).ok);
  g_assert_false(set_max_parallel_downloads_text(input, 21).ok);
}

void test_atomic_write() {
  using namespace weecrag;
  const std::string root = make_temp_root();
  const std::string path = root + "/dnf.conf";
  {
    std::ofstream file(path);
    file << "[main]\n# comment\nmax_parallel_downloads=3\n";
  }
  ::chmod(path.c_str(), 0640);
  std::string error;
  g_assert_true(write_dnf_max_parallel_downloads(path, 14, error));
  const std::string content = read_file(path);
  g_assert_nonnull(std::strstr(content.c_str(), "# comment"));
  g_assert_cmpint(read_max_parallel_downloads_text(content).value, ==, 14);
  struct stat info {};
  g_assert_cmpint(::stat(path.c_str(), &info), ==, 0);
  g_assert_cmpint(info.st_mode & 0777, ==, 0640);

  g_assert_false(write_dnf_max_parallel_downloads(path, 99, error));
  g_assert_false(error.empty());

  const std::string link = root + "/link.conf";
  g_assert_cmpint(::symlink(path.c_str(), link.c_str()), ==, 0);
  g_assert_false(write_dnf_max_parallel_downloads(link, 10, error));
  g_assert_false(write_dnf_max_parallel_downloads(root, 10, error));
  std::filesystem::remove_all(root);
}

} // namespace

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  g_test_add_func("/dnf-config/read", test_read_values);
  g_test_add_func("/dnf-config/edit", test_edit_preserves_content);
  g_test_add_func("/dnf-config/atomic-write", test_atomic_write);
  return g_test_run();
}
