#include "core/palette.h"


#include <glib.h>
#include <glibmm/miscutils.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace loadout {

namespace {
bool is_dark_hex(const std::string& hex) {
  if (hex.size() != 7 || hex.front() != '#') return true;
  int v[3] = {0, 0, 0};
  for (int i = 0; i < 3; ++i) {
    const std::string part = hex.substr(1 + i * 2, 2);
    char* end = nullptr;
    const long x = std::strtol(part.c_str(), &end, 16);
    if (end == part.c_str() || *end != '\0') return true;
    v[i] = static_cast<int>(x);
  }
  const double lum = (0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2]) / 255.0;
  return lum < 0.5;
}
} // namespace

namespace {

std::string trim(std::string value) {
  const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
  value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
  return value;
}

std::string strip_comments(std::string css) {
  std::size_t start = 0;
  while ((start = css.find("/*", start)) != std::string::npos) {
    const std::size_t end = css.find("*/", start + 2);
    if (end == std::string::npos) {
      css.erase(start);
      break;
    }
    css.erase(start, end + 2 - start);
  }
  return css;
}

std::string read_file(const std::string& path) {
  std::ifstream file(path);
  if (!file) {
    return {};
  }
  std::ostringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

std::map<std::string, std::string> parse_defines(const std::string& css) {
  std::map<std::string, std::string> colors;
  const std::string clean = strip_comments(css);
  std::istringstream stream(clean);
  std::string line;
  while (std::getline(stream, line)) {
    const std::string key = "@define-color";
    const std::size_t pos = line.find(key);
    if (pos == std::string::npos) {
      continue;
    }
    std::string rest = trim(line.substr(pos + key.size()));
    const std::size_t space = rest.find_first_of(" \t");
    if (space == std::string::npos) {
      continue;
    }
    const std::string name = rest.substr(0, space);
    std::string value = trim(rest.substr(space + 1));
    if (!value.empty() && value.back() == ';') {
      value.pop_back();
    }
    value = trim(value);
    if (!name.empty() && !value.empty()) {
      colors[name] = value;
    }
  }
  return colors;
}

std::string resolve_color(const std::map<std::string, std::string>& colors,
                          const std::string& name,
                          const std::string& fallback) {
  std::string value = colors.count(name) ? colors.at(name) : std::string{};
  for (int depth = 0; depth < 4 && !value.empty() && value.front() == '@'; ++depth) {
    const std::string alias = value.substr(1);
    if (!colors.count(alias)) {
      break;
    }
    value = colors.at(alias);
  }
  if (value.empty() || value.front() == '@') {
    return fallback;
  }
  return value;
}

std::string rgb_to_hex(const std::string& rgb) {
  int values[3] = {-1, -1, -1};
  std::istringstream stream(rgb);
  std::string part;
  for (int index = 0; index < 3 && std::getline(stream, part, ','); ++index) {
    part = trim(part);
    if (part.empty()) {
      return {};
    }
    for (const unsigned char ch : part) {
      if (!std::isdigit(ch)) {
        return {};
      }
    }
    values[index] = std::stoi(part);
    if (values[index] < 0 || values[index] > 255) {
      return {};
    }
  }
  if (values[0] < 0 || values[1] < 0 || values[2] < 0) {
    return {};
  }
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x",
                static_cast<unsigned int>(values[0]) & 0xffu,
                static_cast<unsigned int>(values[1]) & 0xffu,
                static_cast<unsigned int>(values[2]) & 0xffu);
  return buffer;
}

} // namespace

Palette palette_from_gtk_css(const std::string& css, Palette fallback) {
  const auto colors = parse_defines(css);
  if (colors.empty()) {
    return fallback;
  }
  Palette palette = fallback;
  bool any = false;
  const auto take = [&](const char* name, std::string& target) {
    const auto it = colors.find(name);
    if (it == colors.end()) {
      return;
    }
    const std::string value = resolve_color(colors, name, {});
    if (!value.empty()) {
      target = value;
      any = true;
    }
  };
  take("window_bg_color", palette.window_bg);
  take("window_fg_color", palette.window_fg);
  take("accent_bg_color", palette.accent_bg);
  take("accent_fg_color", palette.accent_fg);
  take("card_bg_color", palette.card_bg);
  take("card_fg_color", palette.card_fg);
  take("popover_bg_color", palette.popover_bg);
  take("sidebar_bg_color", palette.sidebar_bg);
  take("destructive_bg_color", palette.destructive_bg);
  take("destructive_fg_color", palette.destructive_fg);
  if (!any) {
    return fallback;
  }
  palette.dark = is_dark_hex(palette.window_bg);
  palette.from_noctalia = true;
  return palette;
}

Palette palette_from_kde_scheme(const std::string& colors, Palette fallback) {
  if (trim(colors).empty()) {
    return fallback;
  }
  Palette palette = fallback;
  bool any = false;
  std::string section;
  std::istringstream stream(colors);
  std::string line;
  while (std::getline(stream, line)) {
    line = trim(line);
    if (line.empty() || line.front() == '#') {
      continue;
    }
    if (line.front() == '[' && line.back() == ']') {
      section = line.substr(1, line.size() - 2);
      continue;
    }
    const std::size_t eq = line.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    const std::string key = trim(line.substr(0, eq));
    const std::string value = rgb_to_hex(line.substr(eq + 1));
    if (value.empty()) {
      continue;
    }
    if (section == "Colors:Window" && key == "BackgroundNormal") {
      palette.window_bg = value;
      palette.card_bg = value;
      any = true;
    } else if (section == "Colors:Window" && key == "ForegroundNormal") {
      palette.window_fg = value;
      palette.card_fg = value;
      any = true;
    } else if (section == "Colors:Selection" && key == "BackgroundNormal") {
      palette.accent_bg = value;
      any = true;
    } else if (section == "Colors:Selection" && key == "ForegroundNormal") {
      palette.accent_fg = value;
      any = true;
    } else if (section == "Colors:Button" && key == "BackgroundNormal") {
      palette.card_bg = value;
      palette.popover_bg = value;
      palette.sidebar_bg = value;
      any = true;
    } else if (section == "Colors:Header" && key == "BackgroundNormal") {
      palette.sidebar_bg = value;
      any = true;
    } else if (section == "Colors:Tooltip" && key == "BackgroundNormal") {
      palette.popover_bg = value;
      any = true;
    } else if (section == "Colors:View" && key == "ForegroundNegative") {
      palette.destructive_bg = value;
      any = true;
    }
  }
  if (!any) {
    return fallback;
  }
  palette.dark = is_dark_hex(palette.window_bg);
  palette.from_noctalia = true;
  return palette;
}

Palette load_system_palette() {
  Palette fallback;
  const std::string config_home = g_get_user_config_dir();
  const std::string data_home = g_get_user_data_dir();

  const std::string noctalia_css =
      Glib::build_filename(config_home, "gtk-4.0", "noctalia.css");
  const std::string css_text = read_file(noctalia_css);
  if (!css_text.empty()) {
    Palette palette = palette_from_gtk_css(css_text, fallback);
    if (palette.from_noctalia) {
      palette.source = noctalia_css;
      return palette;
    }
  }

  const std::string gtk_css = Glib::build_filename(config_home, "gtk-4.0", "gtk.css");
  const std::string gtk_text = read_file(gtk_css);
  if (!gtk_text.empty()) {
    Palette palette = palette_from_gtk_css(gtk_text, fallback);
    if (palette.from_noctalia) {
      palette.source = gtk_css;
      return palette;
    }
  }

  const std::string kde_colors =
      Glib::build_filename(data_home, "color-schemes", "noctalia.colors");
  const std::string kde_text = read_file(kde_colors);
  if (!kde_text.empty()) {
    Palette palette = palette_from_kde_scheme(kde_text, fallback);
    if (palette.from_noctalia) {
      palette.source = kde_colors;
      return palette;
    }
  }
  fallback.dark = is_dark_hex(fallback.window_bg);
  return fallback;
}

std::string palette_css(const Palette& palette) {
  std::ostringstream out;
  out << "@define-color wc_window_bg " << palette.window_bg << ";\n"
      << "@define-color wc_window_fg " << palette.window_fg << ";\n"
      << "@define-color wc_accent_bg " << palette.accent_bg << ";\n"
      << "@define-color wc_accent_fg " << palette.accent_fg << ";\n"
      << "@define-color wc_card_bg " << palette.card_bg << ";\n"
      << "@define-color wc_card_fg " << palette.card_fg << ";\n"
      << "@define-color wc_popover_bg " << palette.popover_bg << ";\n"
      << "@define-color wc_sidebar_bg " << palette.sidebar_bg << ";\n"
      << "@define-color wc_destructive_bg " << palette.destructive_bg << ";\n"
      << "@define-color wc_destructive_fg " << palette.destructive_fg << ";\n";
  return out.str();
}

} // namespace loadout
