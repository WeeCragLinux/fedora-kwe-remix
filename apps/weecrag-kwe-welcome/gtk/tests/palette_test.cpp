#include "core/palette.h"

#include <glib.h>

int main(int argc, char** argv) {
  g_test_init(&argc, &argv, nullptr);
  const std::string css = R"(
/* generated */
@define-color accent_color #a5cbe8;
@define-color accent_bg_color #a5cbe8;
@define-color accent_fg_color #06344b;
@define-color window_bg_color #121415;
@define-color window_fg_color #e2e2e4;
@define-color card_bg_color #1e2022;
@define-color card_fg_color #e2e2e4;
@define-color popover_bg_color #1e2022;
@define-color sidebar_bg_color #1e2022;
@define-color destructive_bg_color #ffb4ab;
@define-color destructive_fg_color #690005;
)";
  const weecrag::Palette parsed = weecrag::palette_from_gtk_css(css);
  g_assert_true(parsed.from_noctalia);
  g_assert_true(parsed.dark);
  g_assert_cmpstr(parsed.window_bg.c_str(), ==, "#121415");
  g_assert_cmpstr(parsed.window_fg.c_str(), ==, "#e2e2e4");
  g_assert_cmpstr(parsed.accent_bg.c_str(), ==, "#a5cbe8");
  g_assert_cmpstr(parsed.accent_fg.c_str(), ==, "#06344b");
  g_assert_cmpstr(parsed.card_bg.c_str(), ==, "#1e2022");

  const std::string kde = R"(
[Colors:Window]
BackgroundNormal=27,25,43
ForegroundNormal=232,228,244
[Colors:Selection]
BackgroundNormal=183,161,232
ForegroundNormal=29,24,48
[Colors:Button]
BackgroundNormal=39,37,58
)";
  const weecrag::Palette k = weecrag::palette_from_kde_scheme(kde);
  g_assert_true(k.from_noctalia);
  g_assert_cmpstr(k.window_bg.c_str(), ==, "#1b192b");
  g_assert_cmpstr(k.accent_bg.c_str(), ==, "#b7a1e8");
  g_assert_cmpstr(k.card_bg.c_str(), ==, "#27253a");
  g_assert_true(k.dark);

  const std::string palette_sheet = weecrag::palette_css(parsed);
  g_assert_nonnull(strstr(palette_sheet.c_str(), "@define-color wc_window_bg #121415;"));
  g_assert_nonnull(strstr(palette_sheet.c_str(), "@define-color wc_accent_bg #a5cbe8;"));
  return g_test_run();
}
