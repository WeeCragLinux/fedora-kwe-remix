#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace weecrag {

struct WallpaperSource {
  std::string id;
  std::string name;
  std::string description;
  std::string url;
  std::string folder;
};

// Fixed wallpaper repositories cloned as the normal user under
// ~/Pictures/Wallpapers/<folder>. URLs and destination folders are never
// supplied by the UI or user input.
[[nodiscard]] const std::vector<WallpaperSource>& wallpaper_catalog();
[[nodiscard]] const WallpaperSource* find_wallpaper_source(std::string_view id);

} // namespace weecrag
