#include "core/browser_catalog.h"

#include <glib.h>

#include <cstring>
#include <set>
#include <string>

namespace {

void test_browser_allowlist() {
  using namespace weecrag;
  const auto& browsers = browser_catalog();
  g_assert_cmpint(static_cast<int>(browsers.size()), ==, 10);
  std::set<std::string> ids;
  std::set<std::string> lgl_keys;
  int chromium_group = 0;
  int mozilla_group = 0;
  for (const auto& browser : browsers) {
    g_assert_false(browser.id.empty());
    g_assert_false(browser.name.empty());
    g_assert_false(browser.description.empty());
    g_assert_false(browser.package.empty());
    g_assert_false(browser.source_label.empty());
    g_assert_false(browser.desktop_ids.empty());
    g_assert_nonnull(std::strstr(browser.icon_resource.c_str(),
                                 "/com/weecrag/kwe-welcome/icons/browsers/"));
    g_assert_true(ids.insert(browser.id).second);
    g_assert_true(lgl_keys.insert(browser.lgl_key).second);
    g_assert_true(browser.lgl_key.rfind("browsers/", 0) == 0);
    if (browser.group == "Chromium-based") {
      ++chromium_group;
    } else if (browser.group == "Mozilla-based") {
      ++mozilla_group;
    } else {
      g_assert_not_reached();
    }
    if (browser.source == BrowserSource::VendorRepo) {
      g_assert_false(browser.repo_url.empty());
      g_assert_false(browser.repo_filename.empty());
      g_assert_true(browser.repo_url.rfind("https://", 0) == 0);
    }
    if (browser.source == BrowserSource::Copr) {
      g_assert_false(browser.copr_project.empty());
    }
  }
  g_assert_cmpint(chromium_group, ==, 5);
  g_assert_cmpint(mozilla_group, ==, 5);

  const auto* firefox = find_browser("firefox");
  g_assert_nonnull(firefox);
  g_assert_cmpstr(firefox->lgl_key.c_str(), ==, "browsers/firefox");
  g_assert_true(firefox->source == BrowserSource::Fedora);
  const auto* chrome = find_browser("chrome");
  g_assert_nonnull(chrome);
  g_assert_true(chrome->source == BrowserSource::Flatpak);
  g_assert_cmpstr(chrome->package.c_str(), ==, "com.google.Chrome");
  const auto* vivaldi = find_browser("vivaldi");
  g_assert_nonnull(vivaldi);
  g_assert_true(vivaldi->source == BrowserSource::VendorRepo);
  const auto* helium = find_browser("helium");
  g_assert_nonnull(helium);
  g_assert_true(helium->source == BrowserSource::Copr);
  g_assert_null(find_browser("brave"));
  g_assert_null(find_browser("internet-explorer"));
  g_assert_null(find_browser("steam"));
}

} // namespace

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  g_test_add_func("/browser-catalog/allowlist", test_browser_allowlist);
  return g_test_run();
}
