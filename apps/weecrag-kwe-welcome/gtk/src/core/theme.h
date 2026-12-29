#pragma once

#include <string>
#include <vector>

namespace weecrag::theme {

// True when the #rrggbb colour is dark by relative luminance. Used for the
// .dark class that selects the fixed status colours.
[[nodiscard]] bool is_dark_hex(const std::string& hex);

// Produces the mono font rule. The ThemeWatcher replaces the family with the
// desktop monospace font.
[[nodiscard]] std::string mono_font_css(const std::string& family);

// Every class whose stylesheet rule uses the mono font stack. The ThemeWatcher
// generates its override for exactly these classes.
[[nodiscard]] const std::vector<std::string>& mono_classes();

// CSS rule applied at APPLICATION + 1 priority with the desktop mono font.
[[nodiscard]] std::string mono_override_css(const std::string& family);

// Pulls the font family out of a desktop font name such as
// "JetBrains Mono 11" or "Adwaita Mono 10.5".
[[nodiscard]] std::string font_family_from_name(const std::string& font_name);

// Directories containing local files imported by an @import statement in the
// user's gtk.css. Remote URLs and resource/data imports are ignored.
[[nodiscard]] std::vector<std::string> local_css_import_dirs(
    const std::string& css, const std::string& base_dir);

} // namespace weecrag::theme
