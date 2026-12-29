#pragma once

#include <string>
#include <vector>

namespace weecrag {

enum class HelperAction {
  ApplyTweaks,
  UpdateSystem,
  InstallLgl,
  InstallBrowser,
  EnableRepo,
};

struct HelperRequest {
  HelperAction action = HelperAction::ApplyTweaks;
  int parallel_downloads = 3;
  std::string browser_id;
  std::string repo_id;
};

struct HelperArgsResult {
  bool ok = false;
  bool help = false;
  HelperRequest request;
  std::string error;
};

// Parses arguments after argv[0]. The privileged helper treats this as a trust
// boundary: exactly one fixed operation is accepted per invocation, with no
// arbitrary package names, paths, or URLs.
[[nodiscard]] HelperArgsResult parse_helper_args(
    const std::vector<std::string>& args);

[[nodiscard]] std::vector<std::string> helper_argv_tweaks(
    const std::string& helper_path, int parallel_downloads);
[[nodiscard]] std::vector<std::string> helper_argv_update(
    const std::string& helper_path);
[[nodiscard]] std::vector<std::string> helper_argv_install_lgl(
    const std::string& helper_path);
[[nodiscard]] std::vector<std::string> helper_argv_install_browser(
    const std::string& helper_path, const std::string& browser_id);
[[nodiscard]] std::vector<std::string> helper_argv_enable_repo(
    const std::string& helper_path, const std::string& repo_id);

} // namespace weecrag
