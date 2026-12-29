#include "core/helper_args.h"

#include "core/browser_catalog.h"
#include "core/dnf_config.h"
#include "core/repo_catalog.h"

#include <cstdlib>

namespace weecrag {
namespace {

bool parse_downloads(const std::string& value, int& output) {
  if (value.empty() || value.size() > 3) {
    return false;
  }
  for (const unsigned char ch : value) {
    if (ch < '0' || ch > '9') {
      return false;
    }
  }
  const int parsed = std::atoi(value.c_str());
  if (parsed < kMinParallelDownloads || parsed > kMaxParallelDownloads) {
    return false;
  }
  output = parsed;
  return true;
}

} // namespace

HelperArgsResult parse_helper_args(const std::vector<std::string>& args) {
  HelperArgsResult result;
  if (args.size() == 1 && (args[0] == "--help" || args[0] == "-h")) {
    result.ok = true;
    result.help = true;
    return result;
  }
  if (args.empty()) {
    result.error = "an operation is required";
    return result;
  }

  if (args[0] == "--apply") {
    if (args.size() != 3 || args[1] != "--parallel-downloads") {
      result.error =
          "--apply requires exactly --parallel-downloads and a value";
      return result;
    }
    int value = 0;
    if (!parse_downloads(args[2], value)) {
      result.error = "parallel downloads must be an integer between 1 and 20";
      return result;
    }
    result.request.action = HelperAction::ApplyTweaks;
    result.request.parallel_downloads = value;
    result.ok = true;
    return result;
  }

  if (args.size() == 1 && args[0] == "--update-system") {
    result.request.action = HelperAction::UpdateSystem;
    result.ok = true;
    return result;
  }

  if (args.size() == 1 && args[0] == "--install-loadout") {
    result.request.action = HelperAction::InstallLgl;
    result.ok = true;
    return result;
  }

  if (args.size() == 2 && args[0] == "--install-browser") {
    if (find_browser(args[1]) == nullptr) {
      result.error = "unknown browser id: " + args[1];
      return result;
    }
    result.request.action = HelperAction::InstallBrowser;
    result.request.browser_id = args[1];
    result.ok = true;
    return result;
  }

  if (args.size() == 2 && args[0] == "--enable-repo") {
    if (find_repository(args[1]) == nullptr) {
      result.error = "unknown repository id: " + args[1];
      return result;
    }
    result.request.action = HelperAction::EnableRepo;
    result.request.repo_id = args[1];
    result.ok = true;
    return result;
  }

  result.error = "unsupported helper arguments";
  return result;
}

std::vector<std::string> helper_argv_tweaks(const std::string& helper_path,
                                            int parallel_downloads) {
  return {helper_path, "--apply", "--parallel-downloads",
          std::to_string(parallel_downloads)};
}

std::vector<std::string> helper_argv_update(const std::string& helper_path) {
  return {helper_path, "--update-system"};
}

std::vector<std::string> helper_argv_install_lgl(
    const std::string& helper_path) {
  return {helper_path, "--install-loadout"};
}

std::vector<std::string> helper_argv_install_browser(
    const std::string& helper_path, const std::string& browser_id) {
  return {helper_path, "--install-browser", browser_id};
}

std::vector<std::string> helper_argv_enable_repo(
    const std::string& helper_path, const std::string& repo_id) {
  return {helper_path, "--enable-repo", repo_id};
}

} // namespace weecrag
