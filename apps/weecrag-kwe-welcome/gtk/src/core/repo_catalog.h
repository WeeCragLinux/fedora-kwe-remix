#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace weecrag {

struct RepositoryEntry {
  std::string id;
  std::string name;
  std::string description;
  // Release package used to detect whether this repository is enabled.
  std::string package;
};

// Fixed third-party repositories that the privileged helper is allowed to
// enable. The helper maps these IDs to fixed official release packages or
// repository configuration; no arbitrary URL or repo file is accepted.
[[nodiscard]] const std::vector<RepositoryEntry>& repository_catalog();
[[nodiscard]] const RepositoryEntry* find_repository(std::string_view id);

} // namespace weecrag
