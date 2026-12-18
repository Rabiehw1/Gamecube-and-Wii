// Copyright 2009 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#pragma once

#include <optional>
#include <string>

// Function Cross-Compatibility
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define unlink _unlink
#define vscprintf _vscprintf

// 64 bit offsets for Windows
#define fseeko _fseeki64
#define ftello _ftelli64
#define atoll _atoi64
#define stat _stat64
#define fstat _fstat64
#define fileno _fileno

extern "C" {
__declspec(dllimport) void __stdcall DebugBreak(void);
}
#define Crash()                                                                                    \
  {                                                                                                \
    DebugBreak();                                                                                  \
  }

namespace Common
{
// Return the Windows error description in the supplied buffer.
const char* StrErrorWrapper(int error, char* buffer, std::size_t length);

// Wrapper functions to get strerror(errno) string, which itself is not threadsafe.
// These functions might change the error code.
std::string StrerrorString(int error);
std::string LastStrerrorString();

// Wrapper function to get GetLastError() string.
// This function might change the error code.
std::string GetLastErrorString();

// Like GetLastErrorString() but if you have already queried the error code.
std::string GetWin32ErrorString(unsigned long error_code);

// Obtains a full path to the specified module.
std::optional<std::wstring> GetModuleName(void* hInstance);

}  // namespace Common
