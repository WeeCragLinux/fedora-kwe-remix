#include "core/helper_args.h"

#include <glib.h>

#include <string>
#include <vector>

namespace {

void expect_rejected(const std::vector<std::string>& args) {
  const auto result = weecrag::parse_helper_args(args);
  g_assert_false(result.ok);
  g_assert_false(result.help);
  g_assert_false(result.error.empty());
}

void test_valid_operations() {
  using namespace weecrag;
  const auto help = parse_helper_args({"--help"});
  g_assert_true(help.ok);
  g_assert_true(help.help);

  const auto tweaks = parse_helper_args({"--apply", "--parallel-downloads", "12"});
  g_assert_true(tweaks.ok);
  g_assert_true(tweaks.request.action == HelperAction::ApplyTweaks);
  g_assert_cmpint(tweaks.request.parallel_downloads, ==, 12);
  g_assert_true(helper_argv_tweaks("/helper", 12) ==
                std::vector<std::string>({"/helper", "--apply",
                                          "--parallel-downloads", "12"}));

  const auto update = parse_helper_args({"--update-system"});
  g_assert_true(update.ok);
  g_assert_true(update.request.action == HelperAction::UpdateSystem);
  g_assert_true(helper_argv_update("/helper") ==
                std::vector<std::string>({"/helper", "--update-system"}));

  const auto lgl = parse_helper_args({"--install-loadout"});
  g_assert_true(lgl.ok);
  g_assert_true(lgl.request.action == HelperAction::InstallLgl);
  g_assert_true(helper_argv_install_lgl("/helper") ==
                std::vector<std::string>({"/helper", "--install-loadout"}));

  const auto browser = parse_helper_args({"--install-browser", "firefox"});
  g_assert_true(browser.ok);
  g_assert_true(browser.request.action == HelperAction::InstallBrowser);
  g_assert_cmpstr(browser.request.browser_id.c_str(), ==, "firefox");
  g_assert_true(helper_argv_install_browser("/helper", "firefox") ==
                std::vector<std::string>({"/helper", "--install-browser", "firefox"}));

  for (const char* repo_id : {"rpmfusion-free", "rpmfusion-nonfree", "terra"}) {
    const auto repo = parse_helper_args({"--enable-repo", repo_id});
    g_assert_true(repo.ok);
    g_assert_true(repo.request.action == HelperAction::EnableRepo);
    g_assert_cmpstr(repo.request.repo_id.c_str(), ==, repo_id);
    g_assert_true(helper_argv_enable_repo("/helper", repo_id) ==
                  std::vector<std::string>({"/helper", "--enable-repo", repo_id}));
  }
}

void test_rejections() {
  expect_rejected({});
  expect_rejected({"--apply"});
  expect_rejected({"--apply", "--parallel-downloads", "0"});
  expect_rejected({"--apply", "--parallel-downloads", "21"});
  expect_rejected({"--apply", "--parallel-downloads", "abc"});
  expect_rejected({"--apply", "--parallel-downloads", "-1"});
  expect_rejected({"--apply", "--parallel-downloads", "5", "--update-system"});
  expect_rejected({"--apply", "--app", "steam"});
  expect_rejected({"--update-system", "--install-lgl"});
  expect_rejected({"--update-system", "--extra"});
  expect_rejected({"--install-loadout", "extra"});
  expect_rejected({"--install-browser"});
  expect_rejected({"--install-browser", "unknown"});
  expect_rejected({"--install-browser", "firefox", "extra"});
  expect_rejected({"--install-browser", "firefox;id"});
  expect_rejected({"--enable-repo"});
  expect_rejected({"--enable-repo", "unknown"});
  expect_rejected({"--enable-repo", "rpmfusion-free", "extra"});
  expect_rejected({"--enable-repo", "terra;id"});
  expect_rejected({"--enable-repo", "https://example.com/repo.rpm"});
  expect_rejected({"--shell", "rm"});
  expect_rejected({"--help", "--update-system"});
}

} // namespace

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  g_test_add_func("/helper-args/valid-operations", test_valid_operations);
  g_test_add_func("/helper-args/rejections", test_rejections);
  return g_test_run();
}
