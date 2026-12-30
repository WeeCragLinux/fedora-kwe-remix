#include "core/browser_catalog.h"
#include "core/dnf_config.h"
#include "core/helper_args.h"
#include "core/repo_catalog.h"

#include <gio/gio.h>
#include <giomm/cancellable.h>
#include <giomm/init.h>
#include <giomm/subprocess.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <glib.h>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <iostream>
#include <string>
#include <sys/file.h>
#include <unistd.h>
#include <vector>

using namespace weecrag;

namespace {

constexpr const char* kDnfConfigPath = "/etc/dnf/dnf.conf";
constexpr const char* kDnfPath = "/usr/bin/dnf";
constexpr const char* kRpmPath = "/usr/bin/rpm";
constexpr const char* kCurlPath = "/usr/bin/curl";
constexpr const char* kFlatpakPath = "/usr/bin/flatpak";
constexpr const char* kRemixctlPath = "/usr/bin/remixctl";
constexpr const char* kFlathubRepoUrl = "https://flathub.org/repo/flathub.flatpakrepo";

struct CommandResult {
  bool success = false;
  bool timed_out = false;
  bool started = false;
  int exit_status = -1;
  std::string output;
  std::string stderr_text;
  std::string error;
};

struct CommunicateContext {
  GMainLoop* loop = nullptr;
  GSubprocess* subprocess = nullptr;
  GCancellable* cancel = nullptr;
  guint timeout_id = 0;
  bool timed_out = false;
  bool communicated = false;
  std::string output;
  std::string stderr_text;
  std::string error;
};

gboolean on_command_timeout(gpointer data) {
  auto* ctx = static_cast<CommunicateContext*>(data);
  ctx->timeout_id = 0;
  ctx->timed_out = true;
  if (ctx->subprocess != nullptr) {
    g_subprocess_force_exit(ctx->subprocess);
  }
  if (ctx->cancel != nullptr) {
    g_cancellable_cancel(ctx->cancel);
  }
  return G_SOURCE_REMOVE;
}

void on_communicate_ready(GObject* source, GAsyncResult* result, gpointer data) {
  auto* ctx = static_cast<CommunicateContext*>(data);
  GBytes* out = nullptr;
  GBytes* err = nullptr;
  GError* error = nullptr;
  const gboolean ok = g_subprocess_communicate_finish(G_SUBPROCESS(source), result,
                                                       &out, &err, &error);
  ctx->communicated = (ok == TRUE);
  if (out != nullptr) {
    gsize length = 0;
    const auto* bytes = static_cast<const char*>(g_bytes_get_data(out, &length));
    ctx->output.assign(bytes, length);
    g_bytes_unref(out);
  }
  if (err != nullptr) {
    gsize length = 0;
    const auto* bytes = static_cast<const char*>(g_bytes_get_data(err, &length));
    ctx->stderr_text.assign(bytes, length);
    g_bytes_unref(err);
  }
  if (error != nullptr) {
    ctx->error = error->message;
    g_error_free(error);
  }
  if (ctx->loop != nullptr) {
    g_main_loop_quit(ctx->loop);
  }
}

CommandResult run_command(const std::vector<std::string>& argv,
                          unsigned timeout_seconds) {
  CommandResult result;
  if (argv.empty()) {
    result.error = "empty command";
    return result;
  }
  Glib::RefPtr<Gio::Subprocess> subprocess;
  try {
    subprocess = Gio::Subprocess::create(
        argv, Gio::Subprocess::Flags::STDOUT_PIPE | Gio::Subprocess::Flags::STDERR_PIPE);
  } catch (const Glib::Error& error) {
    result.error = error.what();
    return result;
  }
  if (!subprocess) {
    result.error = "could not start command";
    return result;
  }
  result.started = true;
  auto cancellable = Gio::Cancellable::create();
  GMainLoop* loop = g_main_loop_new(nullptr, FALSE);
  CommunicateContext ctx;
  ctx.loop = loop;
  ctx.subprocess = subprocess->gobj();
  ctx.cancel = cancellable->gobj();
  ctx.timeout_id = g_timeout_add_seconds(timeout_seconds, on_command_timeout, &ctx);
  g_subprocess_communicate_async(subprocess->gobj(), nullptr, cancellable->gobj(),
                                 on_communicate_ready, &ctx);
  g_main_loop_run(loop);
  if (ctx.timeout_id != 0) {
    g_source_remove(ctx.timeout_id);
  }
  try {
    subprocess->wait();
  } catch (const Glib::Error& error) {
    if (ctx.error.empty()) {
      ctx.error = error.what();
    }
  }
  result.timed_out = ctx.timed_out;
  result.output = std::move(ctx.output);
  result.stderr_text = std::move(ctx.stderr_text);
  result.error = ctx.timed_out ? "command timed out" : ctx.error;
  if (subprocess->get_if_exited()) {
    result.exit_status = subprocess->get_exit_status();
  }
  result.success = ctx.communicated && !ctx.timed_out && result.error.empty() &&
                   subprocess->get_if_exited() && result.exit_status == 0;
  g_main_loop_unref(loop);
  return result;
}

void emit_step(const std::string& id, const std::string& state,
               const std::string& message) {
  std::string clean = message;
  for (char& ch : clean) {
    if (ch == '\n' || ch == '\r' || ch == '\t') {
      ch = ' ';
    }
  }
  std::cout << "STEP " << id << ' ' << state << ' ' << clean << '\n' << std::flush;
}

void emit_log(const std::string& text) {
  std::size_t start = 0;
  while (start <= text.size()) {
    std::size_t end = text.find('\n', start);
    if (end == std::string::npos) {
      end = text.size();
    }
    std::string line = text.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') {
      line.pop_back();
    }
    if (line.size() > 1000) {
      line.resize(1000);
      line += "…";
    }
    if (!line.empty()) {
      std::cout << "LOG " << line << '\n';
    }
    if (end == text.size()) {
      break;
    }
    start = end + 1;
  }
  std::cout << std::flush;
}

void emit_command_output(const CommandResult& result) {
  if (!result.output.empty()) {
    emit_log(result.output);
  }
  if (!result.stderr_text.empty()) {
    emit_log(result.stderr_text);
  }
  if (!result.error.empty()) {
    emit_log(result.error);
  }
}

bool executable_exists(const char* path) {
  return g_file_test(path, G_FILE_TEST_IS_EXECUTABLE);
}

std::string failure_reason(const CommandResult& result) {
  if (result.timed_out) {
    return "timed out";
  }
  if (result.exit_status >= 0) {
    return "failed with exit code " + std::to_string(result.exit_status);
  }
  return result.error.empty() ? "failed to start" : result.error;
}

bool run_step_command(const std::string& id, const std::string& label,
                      const std::vector<std::string>& argv,
                      unsigned timeout_seconds) {
  emit_log("$ " + label);
  const CommandResult result = run_command(argv, timeout_seconds);
  emit_command_output(result);
  if (result.success) {
    emit_step(id, "ok", "completed");
    return true;
  }
  emit_step(id, "failed", failure_reason(result));
  return false;
}

bool package_installed(const std::string& package) {
  if (!executable_exists(kRpmPath)) {
    return false;
  }
  return run_command({kRpmPath, "-q", "--quiet", package}, 20).success;
}

bool flatpak_installed(const std::string& app_id) {
  if (!executable_exists(kFlatpakPath)) {
    return false;
  }
  return run_command({kFlatpakPath, "info", "--system", app_id}, 30).success;
}

bool write_dnf_setting(int value) {
  emit_step("dnf-config", "running", "updating max_parallel_downloads");
  if (read_dnf_max_parallel_downloads(kDnfConfigPath) == value) {
    emit_step("dnf-config", "ok",
              "max_parallel_downloads already " + std::to_string(value));
    return true;
  }
  std::string error;
  if (!write_dnf_max_parallel_downloads(kDnfConfigPath, value, error)) {
    emit_log(error);
    emit_step("dnf-config", "failed", error);
    return false;
  }
  emit_step("dnf-config", "ok",
            "max_parallel_downloads=" + std::to_string(value));
  return true;
}

bool update_system() {
  emit_step("update-system", "running", "running kwe update (remixctl update)");
  if (!executable_exists(kRemixctlPath)) {
    emit_step("update-system", "failed", "remixctl is not installed");
    return false;
  }
  emit_log("$ kwe update (via /usr/bin/remixctl update)");
  const CommandResult result = run_command({kRemixctlPath, "update"}, 3600);
  emit_command_output(result);
  if (result.success) {
    emit_step("update-system", "ok", "update command completed");
    return true;
  }
  emit_step("update-system", "failed", failure_reason(result));
  return false;
}

bool install_lgl() {
  emit_step("install-loadout", "running", "checking KWE System Loadout");
  if (package_installed("weecrag-system-loadout")) {
    emit_step("install-loadout", "skipped", "KWE System Loadout is already installed");
    return true;
  }
  if (!executable_exists(kDnfPath)) {
    emit_step("install-loadout", "failed", "dnf is not installed");
    return false;
  }
  emit_log("$ dnf install -y weecrag-system-loadout");
  const CommandResult result =
      run_command({kDnfPath, "install", "-y", "weecrag-system-loadout"}, 1800);
  emit_command_output(result);
  if (result.success) {
    if (executable_exists(kRemixctlPath)) {
      emit_log("$ kwe lock (via /usr/bin/remixctl lock)");
      const CommandResult lock = run_command({kRemixctlPath, "lock"}, 120);
      emit_command_output(lock);
    }
    emit_step("install-loadout", "ok", "KWE System Loadout installed");
    return true;
  }
  emit_step("install-loadout", "failed", failure_reason(result));
  return false;
}

bool ensure_flathub(const std::string& step_id) {
  if (!executable_exists(kFlatpakPath)) {
    if (!executable_exists(kDnfPath)) {
      emit_step(step_id, "failed", "flatpak and dnf are not installed");
      return false;
    }
    emit_log("$ dnf install -y flatpak");
    const CommandResult install =
        run_command({kDnfPath, "install", "-y", "flatpak"}, 1800);
    emit_command_output(install);
    if (!install.success || !executable_exists(kFlatpakPath)) {
      emit_step(step_id, "failed",
                "could not install flatpak: " + failure_reason(install));
      return false;
    }
  }
  emit_log("$ flatpak remote-add --system --if-not-exists flathub");
  const CommandResult remote =
      run_command({kFlatpakPath, "remote-add", "--system", "--if-not-exists",
                   "flathub", kFlathubRepoUrl},
                  120);
  emit_command_output(remote);
  if (!remote.success) {
    emit_step(step_id, "failed", "could not configure Flathub: " +
                                     failure_reason(remote));
    return false;
  }
  return true;
}

bool add_vendor_repo_and_install(const BrowserEntry& browser,
                                 const std::string& step_id) {
  if (!executable_exists(kCurlPath) || !executable_exists(kDnfPath)) {
    emit_step(step_id, "failed", "curl or dnf is not installed");
    return false;
  }
  GError* temp_error = nullptr;
  gchar* temp_dir_c = g_dir_make_tmp("weecrag-browser-XXXXXX", &temp_error);
  if (temp_dir_c == nullptr) {
    const std::string message =
        temp_error != nullptr ? temp_error->message : "could not create temp directory";
    if (temp_error != nullptr) {
      g_error_free(temp_error);
    }
    emit_step(step_id, "failed", message);
    return false;
  }
  const std::string temp_dir = temp_dir_c;
  g_free(temp_dir_c);
  const std::string repo_path = Glib::build_filename(temp_dir, browser.repo_filename);

  emit_log("$ curl " + browser.repo_url);
  bool ok = run_step_command("browser-repo-download", "download repository definition",
                             {kCurlPath, "-fsSL", "--proto", "=https", "--max-time",
                              "60", "-o", repo_path, browser.repo_url},
                             90);
  if (ok) {
    emit_log("$ dnf config-manager addrepo --from-repofile " + repo_path);
    ok = run_step_command("browser-repo-add", "add repository",
                          {kDnfPath, "config-manager", "addrepo", "--from-repofile",
                           repo_path},
                          120);
  }
  if (ok) {
    emit_log("$ dnf install -y " + browser.package);
    const CommandResult result =
        run_command({kDnfPath, "install", "-y", browser.package}, 1800);
    emit_command_output(result);
    if (result.success) {
      emit_step(step_id, "ok", browser.name + " installed");
    } else {
      emit_step(step_id, "failed", failure_reason(result));
    }
    ok = result.success;
  } else {
    emit_step(step_id, "failed", "repository setup failed");
  }
  ::unlink(repo_path.c_str());
  ::rmdir(temp_dir.c_str());
  return ok;
}

bool install_browser(const std::string& browser_id) {
  const BrowserEntry* browser = find_browser(browser_id);
  const std::string step_id = "browser-" + browser_id;
  if (browser == nullptr) {
    emit_step(step_id, "failed", "unknown browser id");
    return false;
  }
  emit_step(step_id, "running", "checking " + browser->name);

  if (browser->source == BrowserSource::Flatpak) {
    if (flatpak_installed(browser->package)) {
      emit_step(step_id, "skipped", browser->name + " is already installed");
      return true;
    }
    if (!ensure_flathub(step_id)) {
      return false;
    }
    emit_log("$ flatpak install --system flathub " + browser->package);
    const CommandResult result =
        run_command({kFlatpakPath, "install", "--system", "-y", "--noninteractive",
                     "flathub", browser->package},
                    1800);
    emit_command_output(result);
    if (result.success) {
      emit_step(step_id, "ok", browser->name + " installed");
      return true;
    }
    emit_step(step_id, "failed", failure_reason(result));
    return false;
  }

  if (package_installed(browser->package)) {
    emit_step(step_id, "skipped", browser->name + " is already installed");
    return true;
  }
  if (!executable_exists(kDnfPath)) {
    emit_step(step_id, "failed", "dnf is not installed");
    return false;
  }

  if (browser->source == BrowserSource::Fedora) {
    emit_log("$ dnf install -y " + browser->package);
    const CommandResult result =
        run_command({kDnfPath, "install", "-y", browser->package}, 1800);
    emit_command_output(result);
    if (result.success) {
      emit_step(step_id, "ok", browser->name + " installed");
      return true;
    }
    emit_step(step_id, "failed", failure_reason(result));
    return false;
  }

  if (browser->source == BrowserSource::VendorRepo) {
    return add_vendor_repo_and_install(*browser, step_id);
  }

  if (browser->source == BrowserSource::Copr) {
    emit_log("$ dnf copr enable -y " + browser->copr_project);
    const CommandResult enable =
        run_command({kDnfPath, "copr", "enable", "-y", browser->copr_project}, 300);
    emit_command_output(enable);
    if (!enable.success) {
      emit_step(step_id, "failed",
                "could not enable COPR: " + failure_reason(enable));
      return false;
    }
    emit_log("$ dnf install -y " + browser->package);
    const CommandResult result =
        run_command({kDnfPath, "install", "-y", browser->package}, 1800);
    emit_command_output(result);
    if (result.success) {
      emit_step(step_id, "ok", browser->name + " installed");
      return true;
    }
    emit_step(step_id, "failed", failure_reason(result));
    return false;
  }

  emit_step(step_id, "failed", "unsupported browser source");
  return false;
}


std::string read_fedora_major() {
  gchar* contents = nullptr;
  gsize length = 0;
  if (!g_file_get_contents("/etc/os-release", &contents, &length, nullptr)) {
    return {};
  }
  const std::string text(contents, length);
  g_free(contents);
  const std::string key = "VERSION_ID=";
  const std::size_t start = text.find(key);
  if (start == std::string::npos) {
    return {};
  }
  std::size_t begin = start + key.size();
  std::size_t end = text.find('\n', begin);
  if (end == std::string::npos) {
    end = text.size();
  }
  std::string value = text.substr(begin, end - begin);
  if (value.size() >= 2 &&
      ((value.front() == '"' && value.back() == '"') ||
       (value.front() == '\'' && value.back() == '\''))) {
    value = value.substr(1, value.size() - 2);
  }
  if (value.size() < 2 || value.size() > 3) {
    return {};
  }
  for (const unsigned char ch : value) {
    if (ch < '0' || ch > '9') {
      return {};
    }
  }
  return value;
}

bool enable_repository(const std::string& repo_id) {
  const RepositoryEntry* repo = find_repository(repo_id);
  const std::string step_id = "repo-" + repo_id;
  if (repo == nullptr) {
    emit_step(step_id, "failed", "unknown repository id");
    return false;
  }
  emit_step(step_id, "running", "checking " + repo->name);
  if (package_installed(repo->package)) {
    emit_step(step_id, "skipped", repo->name + " is already enabled");
    return true;
  }
  if (!executable_exists(kDnfPath)) {
    emit_step(step_id, "failed", "dnf is not installed");
    return false;
  }

  std::vector<std::string> argv;
  std::string label;
  if (repo_id == "rpmfusion-free" || repo_id == "rpmfusion-nonfree") {
    const std::string major = read_fedora_major();
    if (major.empty()) {
      emit_step(step_id, "failed", "could not determine Fedora release");
      return false;
    }
    const std::string channel =
        repo_id == "rpmfusion-free" ? "free" : "nonfree";
    const std::string url = "https://mirrors.rpmfusion.org/" + channel +
                            "/fedora/rpmfusion-" + channel + "-release-" +
                            major + ".noarch.rpm";
    argv = {kDnfPath, "install", "-y", url};
    label = "dnf install -y " + url;
  } else if (repo_id == "terra") {
    argv = {kDnfPath, "install", "-y", "--nogpgcheck", "--repofrompath",
            "terra,https://repos.fyralabs.com/terra$releasever", "terra-release",
            "terra-gpg-keys"};
    label =
        "dnf install -y --nogpgcheck --repofrompath "
        "terra,https://repos.fyralabs.com/terra$releasever terra-release "
        "terra-gpg-keys";
  } else {
    emit_step(step_id, "failed", "unsupported repository id");
    return false;
  }

  emit_log("$ " + label);
  const CommandResult result = run_command(argv, 1800);
  emit_command_output(result);
  if (result.success) {
    emit_step(step_id, "ok", repo->name + " enabled");
    return true;
  }
  emit_step(step_id, "failed", failure_reason(result));
  return false;
}

void print_usage() {
  std::cout << "Usage:\n"
               "  weecrag-kwe-welcome-helper --apply --parallel-downloads N\n"
               "  weecrag-kwe-welcome-helper --update-system\n"
               "  weecrag-kwe-welcome-helper --install-loadout\n"
               "  weecrag-kwe-welcome-helper --install-browser ID\n"
               "  weecrag-kwe-welcome-helper --enable-repo ID\n";
}

} // namespace

int main(int argc, char* argv[]) {
  Gio::init();
  std::vector<std::string> args;
  for (int index = 1; index < argc; ++index) {
    args.emplace_back(argv[index]);
  }
  const HelperArgsResult parsed = parse_helper_args(args);
  if (parsed.help) {
    print_usage();
    return 0;
  }
  if (!parsed.ok) {
    std::cerr << "weecrag-kwe-welcome-helper: " << parsed.error << '\n';
    return 2;
  }
  if (::geteuid() != 0) {
    std::cerr << "weecrag-kwe-welcome-helper: must run as root through pkexec\n";
    return 2;
  }

  const int lock_fd =
      ::open("/run/lock/weecrag-kwe-welcome.lock", O_CREAT | O_RDWR | O_CLOEXEC, 0600);
  if (lock_fd < 0 || ::flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
    std::cout << "LOG Another KWE Welcome operation is already running.\n";
    std::cout << "DONE failed\n" << std::flush;
    if (lock_fd >= 0) {
      ::close(lock_fd);
    }
    return 3;
  }

  emit_log("operation: " + std::string(args[0]));
  bool ok = false;
  switch (parsed.request.action) {
    case HelperAction::ApplyTweaks:
      ok = write_dnf_setting(parsed.request.parallel_downloads);
      break;
    case HelperAction::UpdateSystem:
      ok = update_system();
      break;
    case HelperAction::InstallLgl:
      ok = install_lgl();
      break;
    case HelperAction::InstallBrowser:
      ok = install_browser(parsed.request.browser_id);
      break;
    case HelperAction::EnableRepo:
      ok = enable_repository(parsed.request.repo_id);
      break;
  }

  emit_log(std::string("result: ") + (ok ? "ok" : "failed"));
  std::cout << (ok ? "DONE ok\n" : "DONE failed\n") << std::flush;
  ::flock(lock_fd, LOCK_UN);
  ::close(lock_fd);
  return ok ? 0 : 1;
}
