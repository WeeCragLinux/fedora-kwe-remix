#include "core/wallpaper_catalog.h"

#include <algorithm>

namespace weecrag {

const std::vector<WallpaperSource>& wallpaper_catalog() {
  static const std::vector<WallpaperSource> sources{
      {"theblackdon", "TheBlackDon",
       "Community wallpaper collection from TheBlackDon.",
       "https://github.com/theblack-don/Wallpapers", "TheBlackDon"},
      {"linuxgamerlife", "LinuxGamerLife",
       "Wallpapers from LinuxGamerLife.",
       "https://github.com/linuxgamerlife/wallpapers", "LinuxGamerLife"},
      {"weecrag", "WeeCrag",
       "Wallpapers from WeeCrag.",
       "https://github.com/WeeCragLinux/wallpapers", "WeeCrag"},
  };
  return sources;
}

const WallpaperSource* find_wallpaper_source(std::string_view id) {
  const auto& sources = wallpaper_catalog();
  const auto it = std::find_if(sources.begin(), sources.end(),
                               [id](const WallpaperSource& source) {
                                 return source.id == id;
                               });
  return it == sources.end() ? nullptr : &*it;
}

} // namespace weecrag
