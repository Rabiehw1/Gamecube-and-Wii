// Copyright 2008 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#include "Common/FileSearch.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

#include "Common/CommonPaths.h"
#include "Common/Logging/Log.h"
#include "Common/StringUtil.h"

#include <windows.h>

namespace fs = std::filesystem;

namespace Common
{
std::vector<std::string> DoFileSearch(std::span<const std::string_view> directories,
                                      std::span<const std::string_view> exts, bool recursive)
{
  const bool accept_all = exts.empty();

  std::vector<fs::path> native_exts;
  for (const auto& ext : exts)
    native_exts.push_back(StringToPath(ext));

  // N.B. This avoids doing any copies
  auto ext_matches = [&native_exts](const fs::path& path) {
    const std::basic_string_view<fs::path::value_type> native_path = path.native();
    return std::ranges::any_of(native_exts, [&native_path](const auto& ext) {
      const auto compare_len = ext.native().length();
      if (native_path.length() < compare_len)
        return false;
      const auto substr_to_compare = native_path.substr(native_path.length() - compare_len);
      return CompareStringOrdinal(substr_to_compare.data(), static_cast<int>(compare_len),
                                  ext.c_str(), static_cast<int>(compare_len), TRUE) == CSTR_EQUAL;
    });
  };

  std::vector<std::string> result;
  auto add_filtered = [&](const fs::directory_entry& entry) {
    auto& path = entry.path();
    if (accept_all || (!entry.is_directory() && ext_matches(path)))
      result.emplace_back(PathToString(path));
  };
  for (const auto& directory : directories)
  {
    {
      fs::path directory_path = StringToPath(directory);
      std::error_code error;
      if (recursive)
      {
        for (auto it = fs::recursive_directory_iterator(directory_path, error);
             it != fs::recursive_directory_iterator(); it.increment(error))
          add_filtered(*it);
      }
      else
      {
        for (auto it = fs::directory_iterator(directory_path, error);
             it != fs::directory_iterator(); it.increment(error))
          add_filtered(*it);
      }
      if (error)
        ERROR_LOG_FMT(COMMON, "{} error on {}: {}", __func__, directory, error.message());
    }
  }

  // Remove duplicates (occurring because caller gave e.g. duplicate or overlapping directories -
  // not because std::filesystem returns duplicates). Also note that this pathname-based uniqueness
  // isn't as thorough as std::filesystem::equivalent.
  std::ranges::sort(result);
  const auto unique_result = std::ranges::unique(result);
  result.erase(unique_result.begin(), unique_result.end());

  // Dolphin expects to be able to use "/" (DIR_SEP) everywhere.
  // std::filesystem uses the OS separator.
  constexpr fs::path::value_type os_separator = fs::path::preferred_separator;
  static_assert(os_separator == DIR_SEP_CHR || os_separator == '\\', "Unsupported path separator");
  if constexpr (os_separator != DIR_SEP_CHR)
  {
    for (auto& path : result)
      std::ranges::replace(path, '\\', DIR_SEP_CHR);
  }

  return result;
}

}  // namespace Common
