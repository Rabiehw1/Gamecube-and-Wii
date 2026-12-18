// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Gekko and Broadway are two apps built from this one codebase: Gekko plays
// GameCube games and Broadway plays Wii games. The app is chosen by the name
// of the executable (gekko.exe or broadway.exe), so one build gives both.

#pragma once

#include <string>

namespace Common::Product
{
enum class Console
{
  GameCube,
  Wii,
};

// Picks the app from an executable path. Names starting with "broadway" are
// the Wii app; anything else is the GameCube app. Called once at start-up;
// if it is never called, the first query uses the running executable's path.
void Init(const std::string& exe_path);

Console Get();
inline bool IsGameCube()
{
  return Get() == Console::GameCube;
}
inline bool IsWii()
{
  return Get() == Console::Wii;
}

// "Gekko" or "Broadway".
const std::string& Name();
// "GameCube" or "Wii".
const std::string& ConsoleName();
// The other app and its console, for messages such as "open it with Broadway".
const std::string& OtherName();
const std::string& OtherConsoleName();
}  // namespace Common::Product
