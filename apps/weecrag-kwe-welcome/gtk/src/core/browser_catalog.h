#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace weecrag {

enum class BrowserSource { Fedora, VendorRepo, Copr, Flatpak };

// Browser entries synced from LGL System Loadout 3.0.2-4 (src/core/catalog.cpp
// and data/icons). Icons are bundled from the same pinned source under the
// LGL MIT license.
struct BrowserEntry {
  std::string id;
  std::string lgl_key;
  std::string name;
  std::string description;
  std::string group;
  BrowserSource source = BrowserSource::Fedora;
  std::string source_label;
  // DNF package name or Flatpak application id.
  std::string package;
  // Fixed upstream repository URL and temporary filename for VendorRepo.
  std::string repo_url;
  std::string repo_filename;
  // Fixed COPR project for Copr.
  std::string copr_project;
  std::vector<std::string> desktop_ids;
  std::string icon_resource;
};

[[nodiscard]] const std::vector<BrowserEntry>& browser_catalog();

[[nodiscard]] const BrowserEntry* find_browser(std::string_view id);

} // namespace weecrag
