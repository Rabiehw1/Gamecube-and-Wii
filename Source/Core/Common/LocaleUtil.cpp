// Copyright 2026 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#include "Common/LocaleUtil.h"

#include <locale.h>

namespace Common
{
std::locale GetEnvironmentLocale()
{
  if (_locale_t loc = _create_locale(LC_ALL, ""))
  {
    _free_locale(loc);
    return std::locale{""};
  }
  return std::locale::classic();
}
}  // Namespace Common
