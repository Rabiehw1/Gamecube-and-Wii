// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// The settings the Arcadia game menu shows on its Settings pages, and the same
// list as Arcadia's settings catalogue (JSON) for --list-settings.
//
// Values are handled as the text the settings files hold ("True", "6", "Vulkan"),
// so the menu, the catalogue and Arcadia agree on every value.

#pragma once

#include <functional>
#include <string>
#include <vector>

#include "Common/Config/ConfigInfo.h"

namespace GameMenuSettings
{
enum class SettingKind
{
  Toggle,
  Choice,
  Range,
};

struct SettingChoice
{
  std::string value;  // as written to the settings file
  std::string label;
};

struct Setting
{
  std::string page;
  std::string title;
  std::string hint;
  SettingKind kind = SettingKind::Toggle;
  bool live = false;   // applies at once; otherwise from the next game
  bool audio = false;  // the sound stream must be refreshed after a change
  Config::Location location;
  std::string default_value;
  std::vector<SettingChoice> choices;
  int min = 0, max = 0, step = 1;
  std::function<std::string()> get;
  // Must be called on the host (UI) thread; the caller saves the configuration.
  std::function<void(const std::string&)> set;
};

// The settings for the running app (Gekko or Broadway), in page order.
const std::vector<Setting>& GetSettings();

// Index of `value` in the setting's choices, or -1.
int FindChoice(const Setting& setting, const std::string& value);

// The value one step from `current`: the next or previous choice (wrapping),
// the other state of a toggle, or a range moved by its step.
std::string StepValue(const Setting& setting, const std::string& current, int direction);

// What the menu shows for a value: the choice's label, On / Off, or the number.
std::string ValueLabel(const Setting& setting, const std::string& value);

// The settings kept in the app's main settings file (Config/Gekko.ini), as
// Arcadia's settings catalogue: a JSON array of section, key, kind, default,
// choices, title, page, group and hint.
std::string CatalogueJson();
}  // namespace GameMenuSettings
