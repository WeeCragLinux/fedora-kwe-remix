#pragma once

#include <string>

namespace weecrag {

// Replaces every non-alphanumeric character in a window title with '-'.
[[nodiscard]] std::string snapshot_filename(const std::string& title);

// Renders every visible toplevel window to <directory>/<title>.png.
bool snapshot_windows(const std::string& directory);

} // namespace weecrag
