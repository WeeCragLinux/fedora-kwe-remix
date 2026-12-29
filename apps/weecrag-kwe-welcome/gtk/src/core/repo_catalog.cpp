#include "core/repo_catalog.h"

#include <algorithm>

namespace weecrag {

const std::vector<RepositoryEntry>& repository_catalog() {
  static const std::vector<RepositoryEntry> repos{
      {"rpmfusion-free", "RPM Fusion Free",
       "Open-source software and codecs Fedora cannot ship directly.",
       "rpmfusion-free-release"},
      {"rpmfusion-nonfree", "RPM Fusion Nonfree",
       "Redistributable proprietary software and drivers, such as Steam and "
       "NVIDIA drivers.",
       "rpmfusion-nonfree-release"},
      {"terra", "Terra",
       "Community software repository for Fedora from Fyra Labs.",
       "terra-release"},
  };
  return repos;
}

const RepositoryEntry* find_repository(std::string_view id) {
  const auto& repos = repository_catalog();
  const auto it = std::find_if(repos.begin(), repos.end(),
                               [id](const RepositoryEntry& repo) {
                                 return repo.id == id;
                               });
  return it == repos.end() ? nullptr : &*it;
}

} // namespace weecrag
