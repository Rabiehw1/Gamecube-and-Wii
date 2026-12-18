// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "Common/Product.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <string>

#include "Common/FileUtil.h"

namespace Common::Product
{
namespace
{
std::atomic<int> s_console{-1};

Console FromPath(const std::string& exe_path)
{
  std::string name = exe_path;
  const size_t slash = name.find_last_of("/\\");
  if (slash != std::string::npos)
    name.erase(0, slash + 1);
  std::ranges::transform(name, name.begin(),
                         [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return name.starts_with("broadway") ? Console::Wii : Console::GameCube;
}
}  // namespace

void Init(const std::string& exe_path)
{
  s_console = static_cast<int>(FromPath(exe_path));
}

Console Get()
{
  int value = s_console;
  if (value < 0)
  {
    Init(File::GetExePath());
    value = s_console;
  }
  return static_cast<Console>(value);
}

const std::string& Name()
{
  static const std::string gekko = "Gekko", broadway = "Broadway";
  return IsWii() ? broadway : gekko;
}

const std::string& ConsoleName()
{
  static const std::string gamecube = "GameCube", wii = "Wii";
  return IsWii() ? wii : gamecube;
}

const std::string& OtherName()
{
  static const std::string gekko = "Gekko", broadway = "Broadway";
  return IsWii() ? gekko : broadway;
}

const std::string& OtherConsoleName()
{
  static const std::string gamecube = "GameCube", wii = "Wii";
  return IsWii() ? gamecube : wii;
}
}  // namespace Common::Product
