// Copyright 2010 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#pragma once

#include "Common/Logging/LogManager.h"

class ConsoleListener : public Common::Log::LogListener
{
public:
  ConsoleListener();
  ~ConsoleListener() override;

  void Log(Common::Log::LogLevel level, const char* text) override;

private:
};
