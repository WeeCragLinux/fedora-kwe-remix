#include "core/wallpaper_catalog.h"

#include <glib.h>

#include <set>
#include <string>

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  const auto& sources = weecrag::wallpaper_catalog();
  g_assert_cmpint(static_cast<int>(sources.size()), ==, 3);
  std::set<std::string> ids;
  for (const auto& source : sources) {
    g_assert_false(source.id.empty());
    g_assert_false(source.name.empty());
    g_assert_false(source.url.empty());
    g_assert_false(source.folder.empty());
    g_assert_true(source.url.rfind("https://github.com/", 0) == 0);
    g_assert_true(source.folder.find('/') == std::string::npos);
    g_assert_true(ids.insert(source.id).second);
    g_assert_true(weecrag::find_wallpaper_source(source.id) == &source);
  }
  g_assert_null(weecrag::find_wallpaper_source("unknown"));
  return g_test_run();
}
