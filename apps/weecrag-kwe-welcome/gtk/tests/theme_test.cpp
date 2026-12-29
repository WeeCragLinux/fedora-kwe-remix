#include "core/theme.h"

#include <glib.h>

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace {

void test_dark_luminance() {
  g_assert_true(weecrag::theme::is_dark_hex("#000000"));
  g_assert_true(weecrag::theme::is_dark_hex("#0c101e"));
  g_assert_false(weecrag::theme::is_dark_hex("#ffffff"));
  g_assert_false(weecrag::theme::is_dark_hex("#f6e0be"));
  g_assert_true(weecrag::theme::is_dark_hex(""));
  g_assert_true(weecrag::theme::is_dark_hex("#xyzxyz"));
  g_assert_true(weecrag::theme::is_dark_hex("bad"));
}

void test_mono_font_helpers() {
  using namespace weecrag::theme;
  g_assert_cmpstr(font_family_from_name("JetBrains Mono 11").c_str(), ==, "JetBrains Mono");
  g_assert_cmpstr(font_family_from_name("Adwaita Mono 10.5").c_str(), ==, "Adwaita Mono");
  g_assert_cmpstr(font_family_from_name("Monospace").c_str(), ==, "Monospace");
  g_assert_cmpstr(font_family_from_name("  Noto Sans Mono 12  ").c_str(), ==, "Noto Sans Mono");
  g_assert_cmpstr(font_family_from_name("").c_str(), ==, "monospace");

  const std::string css = mono_font_css("Bad\"; color: red; }");
  g_assert_cmpint(static_cast<int>(std::count(css.begin(), css.end(), ';')), ==, 1);
  g_assert_null(std::strchr(css.c_str(), '{'));
  g_assert_null(std::strchr(css.c_str(), '}'));

  const auto& classes = mono_classes();
  for (const char* required : {"wordmark", "mono", "wc-progress-log"}) {
    g_assert_true(std::find(classes.begin(), classes.end(), required) != classes.end());
  }
  const std::string override_css = mono_override_css("JetBrains Mono");
  for (const auto& name : classes) {
    g_assert_nonnull(std::strstr(override_css.c_str(), ("." + name).c_str()));
  }
  g_assert_nonnull(std::strstr(override_css.c_str(), "JetBrains Mono"));
}

void test_local_import_dirs() {
  using namespace weecrag::theme;
  const std::string css =
      "@import \"colors.css\";\n"
      "@import url(\"sub/extra.css\");\n"
      "@import url('https://example.com/remote.css');\n"
      "@import url(resource:///org/example/style.css);\n"
      "@import \"/abs/path/foo.css\";\n"
      "@import url(file:///file/scheme.css);\n"
      "@import \"colors.css\";\n";
  const auto dirs = local_css_import_dirs(css, "/home/user/.config/gtk-4.0");
  g_assert_cmpint(static_cast<int>(dirs.size()), ==, 4);
  g_assert_true(std::find(dirs.begin(), dirs.end(), "/home/user/.config/gtk-4.0") != dirs.end());
  g_assert_true(std::find(dirs.begin(), dirs.end(),
                          "/home/user/.config/gtk-4.0/sub") != dirs.end());
  g_assert_true(std::find(dirs.begin(), dirs.end(), "/abs/path") != dirs.end());
  g_assert_true(std::find(dirs.begin(), dirs.end(), "/file") != dirs.end());
}

} // namespace

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  g_test_add_func("/theme/dark-luminance", test_dark_luminance);
  g_test_add_func("/theme/mono-font-helpers", test_mono_font_helpers);
  g_test_add_func("/theme/local-import-dirs", test_local_import_dirs);
  return g_test_run();
}
