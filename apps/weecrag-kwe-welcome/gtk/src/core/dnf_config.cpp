#include "core/dnf_config.h"

#include <glibmm/miscutils.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace weecrag {
namespace {

constexpr std::size_t kMaxConfigBytes = 512 * 1024;
constexpr const char* kKey = "max_parallel_downloads";

std::string trim(const std::string& value) {
  const auto begin = value.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return {};
  }
  const auto end = value.find_last_not_of(" \t\r\n");
  return value.substr(begin, end - begin + 1);
}

bool parse_int_strict(const std::string& value, int& output) {
  const std::string cleaned = trim(value);
  if (cleaned.empty()) {
    return false;
  }
  for (const unsigned char ch : cleaned) {
    if (ch < '0' || ch > '9') {
      return false;
    }
  }
  errno = 0;
  char* end = nullptr;
  const long parsed = std::strtol(cleaned.c_str(), &end, 10);
  if (errno != 0 || end == cleaned.c_str() || *end != '\0' || parsed < 0 ||
      parsed > 1000000) {
    return false;
  }
  output = static_cast<int>(parsed);
  return true;
}

struct Line {
  std::string content;
  bool had_newline = false;
};

std::vector<Line> split_lines(const std::string& text) {
  std::vector<Line> lines;
  std::size_t start = 0;
  while (start < text.size()) {
    const auto newline = text.find('\n', start);
    if (newline == std::string::npos) {
      std::string content = text.substr(start);
      if (!content.empty() && content.back() == '\r') {
        content.pop_back();
      }
      lines.push_back({content, false});
      break;
    }
    std::string content = text.substr(start, newline - start);
    if (!content.empty() && content.back() == '\r') {
      content.pop_back();
    }
    lines.push_back({content, true});
    start = newline + 1;
  }
  return lines;
}

std::string join_lines(const std::vector<Line>& lines) {
  std::string output;
  for (std::size_t index = 0; index < lines.size(); ++index) {
    output += lines[index].content;
    if (lines[index].had_newline || index + 1 < lines.size()) {
      output += '\n';
    }
  }
  return output;
}

bool section_name(const std::string& line, std::string& name) {
  const std::string trimmed = trim(line);
  if (trimmed.size() < 3 || trimmed.front() != '[' || trimmed.back() != ']') {
    return false;
  }
  name = trim(trimmed.substr(1, trimmed.size() - 2));
  return !name.empty();
}

bool read_limited_file(const std::string& path, std::string& output,
                       bool reject_symlink, std::string& error) {
  struct stat info {};
  if (reject_symlink) {
    if (::lstat(path.c_str(), &info) != 0) {
      if (errno == ENOENT) {
        output.clear();
        return true;
      }
      error = std::strerror(errno);
      return false;
    }
    if (S_ISLNK(info.st_mode)) {
      error = "refusing to follow symlink";
      return false;
    }
    if (!S_ISREG(info.st_mode)) {
      error = "not a regular file";
      return false;
    }
  } else if (::stat(path.c_str(), &info) == 0) {
    if (!S_ISREG(info.st_mode)) {
      error = "not a regular file";
      return false;
    }
  }
  const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | (reject_symlink ? O_NOFOLLOW : 0));
  if (fd < 0) {
    if (errno == ENOENT) {
      output.clear();
      return true;
    }
    error = std::strerror(errno);
    return false;
  }
  output.clear();
  char buffer[8192];
  bool ok = true;
  while (true) {
    const ssize_t count = ::read(fd, buffer, sizeof(buffer));
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      error = std::strerror(errno);
      ok = false;
      break;
    }
    if (count == 0) {
      break;
    }
    if (output.size() + static_cast<std::size_t>(count) > kMaxConfigBytes) {
      error = "configuration file is too large";
      ok = false;
      break;
    }
    output.append(buffer, static_cast<std::size_t>(count));
  }
  ::close(fd);
  return ok;
}

bool write_all(int fd, const std::string& data) {
  std::size_t done = 0;
  while (done < data.size()) {
    const ssize_t count = ::write(fd, data.data() + done, data.size() - done);
    if (count < 0) {
      if (errno == EINTR) {
        continue;
      }
      return false;
    }
    done += static_cast<std::size_t>(count);
  }
  return true;
}

} // namespace

DnfParallelSetting read_max_parallel_downloads_text(const std::string& text) {
  DnfParallelSetting result;
  std::string current_section;
  bool in_main = false;
  for (const auto& line : split_lines(text)) {
    std::string section;
    if (section_name(line.content, section)) {
      current_section = section;
      in_main = (section == "main");
      continue;
    }
    if (!in_main) {
      continue;
    }
    const std::string trimmed = trim(line.content);
    if (trimmed.empty() || trimmed.front() == '#' || trimmed.front() == ';') {
      continue;
    }
    const auto equals = trimmed.find('=');
    if (equals == std::string::npos) {
      continue;
    }
    if (trim(trimmed.substr(0, equals)) != kKey) {
      continue;
    }
    result.present = true;
    int parsed = 0;
    if (parse_int_strict(trimmed.substr(equals + 1), parsed) &&
        parsed >= kMinParallelDownloads && parsed <= kMaxParallelDownloads) {
      result.value = parsed;
      result.valid = true;
    } else {
      result.value = kDefaultParallelDownloads;
      result.valid = false;
    }
  }
  return result;
}

int read_dnf_max_parallel_downloads(const std::string& path) {
  std::string text;
  std::string error;
  if (!read_limited_file(path, text, false, error)) {
    return kDefaultParallelDownloads;
  }
  return read_max_parallel_downloads_text(text).value;
}

DnfConfigEdit set_max_parallel_downloads_text(const std::string& text, int value) {
  DnfConfigEdit result;
  if (value < kMinParallelDownloads || value > kMaxParallelDownloads) {
    result.error = "parallel downloads must be between 1 and 20";
    return result;
  }

  const std::vector<Line> lines = split_lines(text);
  std::vector<Line> output;
  output.reserve(lines.size() + 3);

  bool in_main = false;
  bool saw_main = false;
  bool inserted = false;

  for (std::size_t index = 0; index < lines.size(); ++index) {
    const std::string& line = lines[index].content;
    std::string section;
    if (section_name(line, section)) {
      in_main = (section == "main");
      if (in_main) {
        saw_main = true;
      }
      output.push_back({line, true});
      if (in_main && !inserted) {
        // Insert only after we know the key is missing; defer by remembering
        // the insertion point instead of writing here.
      }
      continue;
    }

    if (in_main) {
      const std::string trimmed = trim(line);
      if (!trimmed.empty() && trimmed.front() != '#' && trimmed.front() != ';') {
        const auto equals = trimmed.find('=');
        if (equals != std::string::npos &&
            trim(trimmed.substr(0, equals)) == kKey) {
          if (!inserted) {
            output.push_back({std::string(kKey) + "=" + std::to_string(value), true});
            inserted = true;
          }
          // Drop duplicate occurrences inside [main].
          continue;
        }
      }
    }
    output.push_back(lines[index]);
  }

  if (!inserted && saw_main) {
    // Insert directly below the first [main] header.
    auto position = output.begin();
    for (; position != output.end(); ++position) {
      std::string section;
      if (section_name(position->content, section) && section == "main") {
        ++position;
        break;
      }
    }
    output.insert(position, Line{std::string(kKey) + "=" + std::to_string(value), true});
    inserted = true;
  }

  if (!inserted) {
    if (!output.empty() && output.back().had_newline) {
      output.push_back({"", true});
    }
    output.push_back({"[main]", true});
    output.push_back({std::string(kKey) + "=" + std::to_string(value), true});
    inserted = true;
  }

  std::string new_text = join_lines(output);
  if (!new_text.empty() && new_text.back() != '\n') {
    new_text.push_back('\n');
  }

  result.ok = true;
  result.changed = (new_text != text);
  result.text = std::move(new_text);
  return result;
}

bool write_dnf_max_parallel_downloads(const std::string& path, int value,
                                      std::string& error) {
  if (value < kMinParallelDownloads || value > kMaxParallelDownloads) {
    error = "parallel downloads must be between 1 and 20";
    return false;
  }
  struct stat existing {};
  const bool has_existing = (::lstat(path.c_str(), &existing) == 0);
  if (has_existing && (S_ISLNK(existing.st_mode) || !S_ISREG(existing.st_mode))) {
    error = "refusing to replace a non-regular configuration file";
    return false;
  }

  std::string current;
  if (!read_limited_file(path, current, true, error)) {
    return false;
  }
  const DnfConfigEdit edit = set_max_parallel_downloads_text(current, value);
  if (!edit.ok) {
    error = edit.error;
    return false;
  }

  const std::string directory = Glib::path_get_dirname(path);
  if (directory.empty()) {
    error = "configuration path has no directory";
    return false;
  }

  std::string temp_template = directory + "/.dnf.conf.kwe.XXXXXX";
  std::vector<char> temp_buffer(temp_template.begin(), temp_template.end());
  temp_buffer.push_back('\0');
  const int fd = ::mkstemp(temp_buffer.data());
  if (fd < 0) {
    error = std::strerror(errno);
    return false;
  }
  const std::string temp_path(temp_buffer.data());
  bool ok = true;
  if (!write_all(fd, edit.text)) {
    error = std::strerror(errno);
    ok = false;
  }
  if (ok && ::fsync(fd) != 0) {
    error = std::strerror(errno);
    ok = false;
  }
  if (ok) {
    mode_t mode = 0644;
    if (has_existing) {
      mode = existing.st_mode & 0777;
      if (::fchown(fd, existing.st_uid, existing.st_gid) != 0) {
        // Running as root; ownership copy is best-effort for unusual setups.
      }
    }
    if (::fchmod(fd, mode) != 0) {
      error = std::strerror(errno);
      ok = false;
    }
  }
  if (::close(fd) != 0 && ok) {
    error = std::strerror(errno);
    ok = false;
  }
  if (!ok) {
    ::unlink(temp_path.c_str());
    return false;
  }
  if (::rename(temp_path.c_str(), path.c_str()) != 0) {
    error = std::strerror(errno);
    ::unlink(temp_path.c_str());
    return false;
  }
  return true;
}

} // namespace weecrag
