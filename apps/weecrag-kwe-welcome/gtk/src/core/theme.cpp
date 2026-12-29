#include "core/theme.h"

#include <glib.h>
#include <glibmm/miscutils.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace weecrag::theme {
namespace {

double channel(int value) {
  const double normalized = static_cast<double>(value) / 255.0;
  return normalized <= 0.04045 ? normalized / 12.92
                               : std::pow((normalized + 0.055) / 1.055, 2.4);
}

std::string trim(std::string value) {
  const auto not_space = [](unsigned char ch) { return std::isspace(ch) == 0; };
  value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
  value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
  return value;
}

bool has_remote_scheme(const std::string& value) {
  const auto scheme_end = value.find(':');
  if (scheme_end == std::string::npos) {
    return false;
  }
  const std::string scheme = value.substr(0, scheme_end);
  return scheme == "http" || scheme == "https" || scheme == "resource" ||
         scheme == "data" || scheme == "about";
}

} // namespace

bool is_dark_hex(const std::string& hex) {
  if (hex.size() != 7 || hex.front() != '#') {
    return true;
  }
  int values[3] = {0, 0, 0};
  for (int index = 0; index < 3; ++index) {
    const std::string part = hex.substr(1 + index * 2, 2);
    char* end = nullptr;
    const long value = std::strtol(part.c_str(), &end, 16);
    if (end == part.c_str() || *end != '\0') {
      return true;
    }
    values[index] = static_cast<int>(value);
  }
  const double luminance = 0.2126 * channel(values[0]) +
                           0.7152 * channel(values[1]) +
                           0.0722 * channel(values[2]);
  return luminance < 0.5;
}

std::string mono_font_css(const std::string& family) {
  std::string safe = family.empty() ? "monospace" : family;
  safe.erase(std::remove_if(safe.begin(), safe.end(), [](char ch) {
               return ch == '"' || ch == '\n' || ch == '\r' || ch == ';' ||
                      ch == '{' || ch == '}';
             }),
             safe.end());
  return "font-family: \"" + safe + "\", \"Adwaita Mono\", \"JetBrains Mono\", monospace;";
}

const std::vector<std::string>& mono_classes() {
  static const std::vector<std::string> classes{
      "wordmark", "mono", "wc-progress-log"};
  return classes;
}

std::string mono_override_css(const std::string& family) {
  std::string selector;
  for (const auto& name : mono_classes()) {
    if (!selector.empty()) {
      selector += ", ";
    }
    selector += "." + name;
  }
  // TextView children hold their own rule with the default mono stack.
  selector += ", .wc-progress-log > text";
  return selector + " { " + mono_font_css(family) + " }";
}

std::string font_family_from_name(const std::string& font_name) {
  const std::string trimmed = trim(font_name);
  if (trimmed.empty()) {
    return "monospace";
  }
  const auto split = trimmed.find_last_of(" \t");
  if (split == std::string::npos) {
    return trimmed;
  }
  const std::string tail = trim(trimmed.substr(split + 1));
  if (tail.empty()) {
    return trimmed;
  }
  bool numeric = true;
  for (const unsigned char ch : tail) {
    if ((ch < '0' || ch > '9') && ch != '.') {
      numeric = false;
      break;
    }
  }
  if (!numeric) {
    return trimmed;
  }
  const std::string family = trim(trimmed.substr(0, split));
  return family.empty() ? "monospace" : family;
}

std::vector<std::string> local_css_import_dirs(const std::string& css,
                                               const std::string& base_dir) {
  std::vector<std::string> dirs;
  const auto add_dir = [&dirs](const std::string& path) {
    std::string dir = Glib::path_get_dirname(path);
    if (!dir.empty() && std::find(dirs.begin(), dirs.end(), dir) == dirs.end()) {
      dirs.push_back(dir);
    }
  };

  std::size_t pos = 0;
  while ((pos = css.find("@import", pos)) != std::string::npos) {
    pos += 7;
    while (pos < css.size() && std::isspace(static_cast<unsigned char>(css[pos])) != 0) {
      ++pos;
    }
    std::size_t end = css.find(';', pos);
    if (end == std::string::npos) {
      end = css.size();
    }
    std::string value = trim(css.substr(pos, end - pos));
    pos = end;

    if (value.rfind("url(", 0) == 0) {
      value = trim(value.substr(4));
      if (!value.empty() && value.back() == ')') {
        value.pop_back();
      }
      value = trim(value);
    }
    if (value.size() >= 2 &&
        ((value.front() == '"' && value.back() == '"') ||
         (value.front() == '\'' && value.back() == '\''))) {
      value = value.substr(1, value.size() - 2);
    }
    if (value.empty() || has_remote_scheme(value)) {
      continue;
    }
    std::string path;
    if (value.rfind("file://", 0) == 0) {
      path = value.substr(7);
    } else if (value.rfind("file:", 0) == 0) {
      path = value.substr(5);
    } else if (value.front() == '/') {
      path = value;
    } else {
      path = Glib::build_filename(base_dir, value);
    }
    add_dir(path);
  }
  return dirs;
}

} // namespace weecrag::theme
