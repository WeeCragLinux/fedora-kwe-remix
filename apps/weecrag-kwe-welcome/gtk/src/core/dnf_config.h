#pragma once

#include <optional>
#include <string>

namespace weecrag {

inline constexpr int kMinParallelDownloads = 1;
inline constexpr int kMaxParallelDownloads = 20;
inline constexpr int kDefaultParallelDownloads = 3;

struct DnfParallelSetting {
  int value = kDefaultParallelDownloads;
  bool present = false;
  bool valid = false;
};

struct DnfConfigEdit {
  bool ok = false;
  bool changed = false;
  std::string text;
  std::string error;
};

// Reads max_parallel_downloads from the [main] section of a DNF configuration.
// Missing, duplicate-malformed or out-of-range values fall back to the Fedora
// default (3).
[[nodiscard]] DnfParallelSetting read_max_parallel_downloads_text(
    const std::string& text);

// Reads the file at PATH, capped at 512 KiB, and falls back to 3 on any error.
[[nodiscard]] int read_dnf_max_parallel_downloads(const std::string& path);

// Replaces the [main] max_parallel_downloads value while preserving comments,
// other keys and other sections. Duplicate keys in [main] are collapsed.
[[nodiscard]] DnfConfigEdit set_max_parallel_downloads_text(
    const std::string& text, int value);

// Atomically writes max_parallel_downloads into PATH. Refuses symlinks and
// non-regular files, caps reads, fsyncs and renames a temp file in the same
// directory.
bool write_dnf_max_parallel_downloads(const std::string& path, int value,
                                      std::string& error);

} // namespace weecrag
