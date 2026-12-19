// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified by Gekko and Broadway contributors on 2026-12-18 for the themed in-game menus.

#include "Core/GameMenuSettings.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include <fmt/format.h>

#include "Common/Config/Config.h"
#include "Common/Product.h"
#include "Common/StringUtil.h"
#include "Core/Config/GraphicsSettings.h"
#include "Core/Config/MainSettings.h"
#include "Core/Config/SYSCONFSettings.h"
#include "Core/Config/WiimoteSettings.h"
#include "Core/HW/SI/SI_Device.h"
#include "Core/HW/Wiimote.h"
#include "VideoCommon/VideoConfig.h"

namespace GameMenuSettings
{
namespace
{
std::string Text(const std::string& value)
{
  return value;
}

template <typename T>
std::string Text(const T& value)
{
  return ValueToString(value);
}

template <typename T>
bool Parse(const std::string& text, T* value)
{
  return TryParse(text, value);
}

bool Parse(const std::string& text, std::string* value)
{
  *value = text;
  return true;
}

// The parts every setting shares: where it is stored, how to read and write it.
template <typename T>
Setting Base(const Config::Info<T>& info, std::string page, std::string title, std::string hint,
             bool live)
{
  Setting setting;
  setting.page = std::move(page);
  setting.title = std::move(title);
  setting.hint = std::move(hint);
  setting.live = live;
  setting.location = info.GetLocation();
  setting.default_value = Text(info.GetDefaultValue());
  setting.get = [&info] { return Text(Config::Get(info)); };
  setting.set = [&info](const std::string& text) {
    T value{};
    if (Parse(text, &value))
      Config::SetBaseOrCurrent(info, value);
  };
  return setting;
}

Setting Toggle(const Config::Info<bool>& info, std::string page, std::string title,
               std::string hint, bool live)
{
  Setting setting = Base(info, std::move(page), std::move(title), std::move(hint), live);
  setting.kind = SettingKind::Toggle;
  return setting;
}

template <typename T>
Setting Choice(const Config::Info<T>& info, std::string page, std::string title, std::string hint,
               bool live, std::vector<SettingChoice> choices)
{
  Setting setting = Base(info, std::move(page), std::move(title), std::move(hint), live);
  setting.kind = SettingKind::Choice;
  setting.choices = std::move(choices);
  return setting;
}

Setting Range(const Config::Info<int>& info, std::string page, std::string title, std::string hint,
              bool live, int min, int max, int step)
{
  Setting setting = Base(info, std::move(page), std::move(title), std::move(hint), live);
  setting.kind = SettingKind::Range;
  setting.min = min;
  setting.max = max;
  setting.step = step;
  return setting;
}

template <typename T>
std::string Number(T value)
{
  return ValueToString(value);
}

void AddVideo(std::vector<Setting>& list)
{
  list.push_back(Toggle(Config::MAIN_FULLSCREEN, "Video", "Start in full screen",
                        "Open games in full screen. Alt + Enter switches while playing.", false));
  list.push_back(Toggle(Config::GFX_VSYNC, "Video", "Vertical sync",
                        "Wait for the display before showing each frame, to stop tearing.", true));
  list.push_back(Choice(Config::GFX_EFB_SCALE, "Video", "Internal resolution",
                        "How sharp 3D graphics are drawn. Higher needs a faster graphics card.",
                        true,
                        {{"0", "Auto (window size)"},
                         {"1", "Native (640x528)"},
                         {"2", "2x (1280x1056)"},
                         {"3", "3x (1920x1584)"},
                         {"4", "4x (2560x2112)"},
                         {"5", "5x (3200x2640)"},
                         {"6", "6x (3840x3168)"},
                         {"8", "8x (5120x4224)"}}));
  list.push_back(Choice(Config::GFX_ASPECT_RATIO, "Video", "Aspect ratio",
                        "The picture's shape. Auto follows the game.", true,
                        {{Number(static_cast<int>(AspectMode::Auto)), "Auto"},
                         {Number(static_cast<int>(AspectMode::ForceWide)), "16:9"},
                         {Number(static_cast<int>(AspectMode::ForceStandard)), "4:3"},
                         {Number(static_cast<int>(AspectMode::Stretch)), "Stretch to window"}}));
  list.push_back(Toggle(Config::GFX_WIDESCREEN_HACK, "Video", "Widescreen hack",
                        "Draw 4:3 games wider. Some games show glitches at the edges.", true));
  list.push_back(Toggle(Config::GFX_CROP_TO_ASPECT_RATIO, "Video", "Crop the border",
                        "Cut the black border some games draw around the picture.", true));
  list.push_back(
      Choice(Config::GFX_ENHANCE_MAX_ANISOTROPY, "Video", "Texture filtering",
             "Keeps textures sharp at steep angles.", true,
             {{Number(static_cast<int>(AnisotropicFilteringMode::Default)), "Game default"},
              {Number(static_cast<int>(AnisotropicFilteringMode::Force2x)), "2x"},
              {Number(static_cast<int>(AnisotropicFilteringMode::Force4x)), "4x"},
              {Number(static_cast<int>(AnisotropicFilteringMode::Force8x)), "8x"},
              {Number(static_cast<int>(AnisotropicFilteringMode::Force16x)), "16x"}}));
  list.push_back(
      Choice(Config::GFX_SHADER_COMPILATION_MODE, "Video", "Shader compilation",
             "Hybrid ubershaders remove most stutter the first time effects appear.", true,
             {{Number(static_cast<int>(ShaderCompilationMode::Synchronous)), "Specialized"},
              {Number(static_cast<int>(ShaderCompilationMode::SynchronousUberShaders)),
               "Exclusive ubershaders"},
              {Number(static_cast<int>(ShaderCompilationMode::AsynchronousUberShaders)),
               "Hybrid ubershaders"},
              {Number(static_cast<int>(ShaderCompilationMode::AsynchronousSkipRendering)),
               "Skip drawing"}}));
  list.push_back(Choice(
      Config::MAIN_GFX_BACKEND, "Video", "Graphics renderer",
      "Try another renderer if a game shows graphics problems.", false,
      {{"D3D", "Direct3D 11"}, {"D3D12", "Direct3D 12"}, {"Vulkan", "Vulkan"}, {"OGL", "OpenGL"}}));
  list.push_back(Toggle(Config::GFX_SHOW_FPS, "Video", "Show frame rate",
                        "Show frames per second in the corner.", true));
}

void AddAudio(std::vector<Setting>& list)
{
  Setting volume = Range(Config::MAIN_AUDIO_VOLUME, "Audio", "Volume", "", true, 0, 100, 5);
  volume.audio = true;
  list.push_back(std::move(volume));
  Setting muted = Toggle(Config::MAIN_AUDIO_MUTED, "Audio", "Mute", "", true);
  muted.audio = true;
  list.push_back(std::move(muted));
  list.push_back(Toggle(Config::MAIN_DSP_HLE, "Audio", "Fast sound processing",
                        "Turn off if a game's sound is wrong. Slower when off.", false));
}

void AddControllers(std::vector<Setting>& list)
{
  const std::vector<SettingChoice> devices = {
      {Number(static_cast<int>(SerialInterface::SIDEVICE_NONE)), "Disconnected"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_GC_CONTROLLER)), "Standard Controller"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_WIIU_ADAPTER)),
       "GameCube Adapter for Wii U"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_GC_STEERING)), "Steering Wheel"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_DANCEMAT)), "Dance Mat"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_GC_TARUKONGA)), "DK Bongos"},
      {Number(static_cast<int>(SerialInterface::SIDEVICE_GC_KEYBOARD)), "Keyboard"},
  };

  if (Common::Product::IsWii())
  {
    const std::vector<SettingChoice> sources = {
        {Number(static_cast<int>(WiimoteSource::None)), "Disconnected"},
        {Number(static_cast<int>(WiimoteSource::Emulated)), "Emulated Wii Remote"},
        {Number(static_cast<int>(WiimoteSource::Real)), "Real Wii Remote"},
    };
    for (int index = 0; index < 4; ++index)
    {
      list.push_back(Choice(Config::GetInfoForWiimoteSource(index), "Controllers",
                            fmt::format("Wii Remote {}", index + 1),
                            index == 0 ? "Buttons are set under Configure buttons." : "", false,
                            sources));
    }
  }

  for (int channel = 0; channel < 4; ++channel)
  {
    list.push_back(Choice(Config::GetInfoForSIDevice(channel), "Controllers",
                          fmt::format("GameCube port {}", channel + 1),
                          channel == 0 ? "Buttons are set under Configure buttons." : "", false,
                          devices));
  }
}

void AddSystem(std::vector<Setting>& list)
{
  list.push_back(Toggle(Config::MAIN_FAST_DISC_SPEED, "System", "Fast disc loading",
                        "Read discs faster than a real drive. A few games need it off.", false));
  list.push_back(Toggle(Config::MAIN_CPU_THREAD, "System", "Dual core",
                        "Faster on most computers. Turn off if a game freezes or crashes.", false));
  list.push_back(Toggle(Config::MAIN_ENABLE_CHEATS, "System", "Cheats",
                        "Apply the cheat codes set for each game.", false));

  if (Common::Product::IsGameCube())
  {
    list.push_back(Choice(Config::MAIN_GC_LANGUAGE, "System", "Console language",
                          "For PAL games that offer several languages.", false,
                          {{"0", "English"},
                           {"1", "German"},
                           {"2", "French"},
                           {"3", "Spanish"},
                           {"4", "Italian"},
                           {"5", "Dutch"}}));
    return;
  }

  // SYSCONF uses u32, serialized as hexadecimal by ValueToString. Match the native getter.
  list.push_back(Choice(Config::SYSCONF_LANGUAGE, "System", "Console language",
                        "The language the Wii and its games use.", false,
                        {{Number(0u), "Japanese"},
                         {Number(1u), "English"},
                         {Number(2u), "German"},
                         {Number(3u), "French"},
                         {Number(4u), "Spanish"},
                         {Number(5u), "Italian"},
                         {Number(6u), "Dutch"},
                         {Number(7u), "Simplified Chinese"},
                         {Number(8u), "Traditional Chinese"},
                         {Number(9u), "Korean"}}));
  list.push_back(Toggle(Config::SYSCONF_WIDESCREEN, "System", "Widescreen TV",
                        "Games draw a 16:9 picture where they can.", false));
  list.push_back(Choice(Config::SYSCONF_SENSOR_BAR_POSITION, "System", "Sensor bar",
                        "Where the sensor bar sits.", false,
                        {{Number(0u), "Below the TV"}, {Number(1u), "Above the TV"}}));
  list.push_back(Toggle(Config::SYSCONF_PROGRESSIVE_SCAN, "System", "Progressive scan",
                        "480p output, for games that support it.", false));
  list.push_back(Toggle(Config::SYSCONF_PAL60, "System", "PAL60",
                        "60 Hz in PAL games, for games that support it.", false));
}

void AddInterface(std::vector<Setting>& list)
{
  list.push_back(Toggle(Config::MAIN_OSD_MESSAGES, "Interface", "On-screen messages",
                        "Notes such as \"State saved\" in the corner.", true));
  list.push_back(
      Toggle(Config::MAIN_CONFIRM_ON_STOP, "Interface", "Confirm before stopping", "", true));
}

std::vector<Setting> Build()
{
  std::vector<Setting> list;
  AddVideo(list);
  AddAudio(list);
  AddControllers(list);
  AddSystem(list);
  AddInterface(list);
  return list;
}

// JSON string literal for `text`.
std::string Quote(std::string_view text)
{
  std::string out = "\"";
  for (const char ch : text)
  {
    switch (ch)
    {
    case '"':
      out += "\\\"";
      break;
    case '\\':
      out += "\\\\";
      break;
    case '\n':
      out += "\\n";
      break;
    default:
      if (static_cast<unsigned char>(ch) < 0x20)
        out += fmt::format("\\u{:04x}", ch);
      else
        out += ch;
    }
  }
  return out + "\"";
}

std::string CatalogueEntry(const Setting& setting)
{
  std::string kind = "integer";
  std::string default_value = setting.default_value;
  std::string choices;
  if (setting.kind == SettingKind::Toggle)
  {
    kind = "bool";
    default_value = setting.default_value == ValueToString(true) ? "true" : "false";
  }
  else if (setting.kind == SettingKind::Choice)
  {
    kind = "enum";
    default_value = Quote(setting.default_value);
    for (const SettingChoice& choice : setting.choices)
      choices += (choices.empty() ? "" : ", ") + Quote(choice.value);
  }
  return fmt::format("{{\"section\": {}, \"key\": {}, \"kind\": \"{}\", \"default\": {}, "
                     "\"choices\": [{}], \"title\": {}, \"page\": {}, \"group\": \"\", "
                     "\"hint\": {}}}",
                     Quote(setting.location.section), Quote(setting.location.key), kind,
                     default_value, choices, Quote(setting.title), Quote(setting.page),
                     Quote(setting.hint));
}
}  // namespace

const std::vector<Setting>& GetSettings()
{
  static const std::vector<Setting> settings = Build();
  return settings;
}

int FindChoice(const Setting& setting, const std::string& value)
{
  for (size_t i = 0; i < setting.choices.size(); ++i)
  {
    if (setting.choices[i].value == value)
      return static_cast<int>(i);
  }
  return -1;
}

std::string StepValue(const Setting& setting, const std::string& current, int direction)
{
  switch (setting.kind)
  {
  case SettingKind::Toggle:
  {
    bool on = false;
    TryParse(current, &on);
    return ValueToString(!on);
  }
  case SettingKind::Choice:
  {
    if (setting.choices.empty())
      return current;
    const int count = static_cast<int>(setting.choices.size());
    const int index = FindChoice(setting, current);
    const int next = index < 0 ? 0 : ((index + direction) % count + count) % count;
    return setting.choices[next].value;
  }
  case SettingKind::Range:
  {
    int value = setting.min;
    TryParse(current, &value);
    value = std::clamp(value + direction * setting.step, setting.min, setting.max);
    return ValueToString(value);
  }
  }
  return current;
}

std::string ValueLabel(const Setting& setting, const std::string& value)
{
  switch (setting.kind)
  {
  case SettingKind::Toggle:
  {
    bool on = false;
    TryParse(value, &on);
    return on ? "On" : "Off";
  }
  case SettingKind::Choice:
  {
    const int index = FindChoice(setting, value);
    return index < 0 ? value : setting.choices[index].label;
  }
  case SettingKind::Range:
    return setting.audio ? value + "%" : value;
  }
  return value;
}

std::string CatalogueJson()
{
  std::string out = "[\n";
  bool first = true;
  for (const Setting& setting : GetSettings())
  {
    // Only the main settings file; graphics, Wii Remote and Wii system settings live elsewhere.
    if (setting.location.system != Config::System::Main)
      continue;
    out += (first ? "  " : ",\n  ") + CatalogueEntry(setting);
    first = false;
  }
  return out + "\n]\n";
}
}  // namespace GameMenuSettings
