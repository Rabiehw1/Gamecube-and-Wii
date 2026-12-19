// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// Modified by Gekko and Broadway contributors on 2026-12-18 for the themed in-game menus.

#include "VideoCommon/GameMenu.h"

#include <algorithm>
#include <cmath>
#include <fmt/format.h>
#include <imgui.h>

#include "Common/FileUtil.h"
#include "Common/Product.h"
#include "Core/GameMenuSettings.h"
#include "VideoCommon/AbstractTexture.h"

namespace VideoCommon
{
GameMenu g_game_menu;
namespace
{
using Action = GameMenuAction;
using RequestType = GameMenuRequest;
constexpr ImU32 WHITE = IM_COL32(246, 246, 253, 255);
constexpr ImU32 SOFT = IM_COL32(183, 186, 207, 255);
constexpr ImU32 LINE = IM_COL32(235, 240, 255, 38);

struct Canvas
{
  ImDrawList* draw;
  ImFont* font;
  float scale, origin, top;
  ImU32 panel, accent, light;
  bool clickable;

  ImVec2 P(float x, float y) const { return {origin + x * scale, top + y * scale}; }
  void Box(float x, float y, float w, float h, ImU32 fill, float r = 0, ImU32 border = 0) const
  {
    draw->AddRectFilled(P(x, y), P(x + w, y + h), fill, r * scale);
    if (border)
      draw->AddRect(P(x, y), P(x + w, y + h), border, r * scale, 0, 1.8f * scale);
  }
  void Card(float w) const
  {
    Box(-5, 6, w + 10, 796, IM_COL32(0, 0, 0, 80), 30);
    Box(0, 0, w, 792, panel, 26, LINE);
  }
  void Text(float x, float y, float size, const std::string& label, ImU32 color, float width,
            float align = 0, ImFont* face = nullptr) const
  {
    if (!face)
      face = font;
    float px = scale * size;
    float length = face->CalcTextSizeA(px, 100000, 0, label.c_str()).x;
    if (length > width * scale)
    {
      px *= width * scale / length;
      length = width * scale;
    }
    auto pos = P(x, y);
    pos.x += (width * scale - length) * align;
    pos.y -= px / 2;
    draw->AddText(face, px, pos, color, label.c_str());
  }
  bool Click(float x, float y, float w, float h) const
  {
    return clickable && ImGui::IsMouseClicked(0) &&
           ImGui::IsMouseHoveringRect(P(x, y), P(x + w, y + h), false);
  }
  void Symbol(int tab, float x, float y, ImU32 color) const
  {
    const float pen = 1.8f * scale;
    auto line = [&](float x1, float y1, float x2, float y2) {
      draw->AddLine(P(x + x1, y + y1), P(x + x2, y + y2), color, pen);
    };
    auto circle = [&](float dx, float dy, float r) {
      draw->AddCircle(P(x + dx, y + dy), r * scale, color, 16, pen);
    };
    switch (tab)
    {
    case 0:
      for (int i : {-1, 1})
      {
        line(-10, 5.f * i, 4.f * i - 3, 5.f * i);
        line(4.f * i + 3, 5.f * i, 10, 5.f * i);
        circle(4.f * i, 5.f * i, 2.6f);
      }
      break;
    case 1:
      draw->AddRect(P(x - 10, y - 8), P(x + 10, y + 6), color, 3 * scale, 0, pen);
      line(0, 6, 0, 10);
      line(-5, 10, 5, 10);
      break;
    case 2:
      line(-9, -4, -5, -4);
      line(-9, 4, -5, 4);
      line(-9, -4, -9, 4);
      line(-5, -4, 1, -9);
      line(-5, 4, 1, 9);
      line(1, -9, 1, 9);
      for (float radius : {6.f, 10.f})
      {
        draw->PathArcTo(P(x, y), radius * scale, -.75f, .75f, 10);
        draw->PathStroke(color, 0, pen);
      }
      break;
    case 3:
      draw->AddRect(P(x - 11, y - 7), P(x + 11, y + 7), color, 6 * scale, 0, pen);
      line(-8, 0, -2, 0);
      line(-5, -3, -5, 3);
      circle(4, 1, 1);
      circle(7, -2, 1);
      break;
    case 4:
      draw->AddRect(P(x - 7, y - 7), P(x + 7, y + 7), color, 2 * scale, 0, pen);
      circle(0, 0, 3);
      for (float p : {-4.f, 0.f, 4.f})
        for (float sign : {-1.f, 1.f})
        {
          line(p, 7 * sign, p, 11 * sign);
          line(7 * sign, p, 11 * sign, p);
        }
      break;
    }
  }
  void Arrow(float x, float y, int direction) const
  {
    const float dx = 7.0f * direction;
    draw->AddLine(P(x, y - 8), P(x + dx, y), accent, 2 * scale);
    draw->AddLine(P(x + dx, y), P(x, y + 8), accent, 2 * scale);
  }
};

struct Row
{
  std::string title, value, hint;
  GameMenuRequest request;
  bool enabled = true;
  bool toggle = false;
};

std::vector<Row> SettingsRows(int tab, const GameMenuContext& ctx)
{
  std::vector<Row> rows;
  auto pane = [&](MenuPane id, const char* title, const char* hint) {
    rows.push_back({title, "", hint, RequestType(Action::NativePane, static_cast<int>(id))});
  };
  if (tab == 0)
  {
    rows.push_back(
        {"Screenshot", "", "Capture the game without the menu.", RequestType(Action::Screenshot)});
    rows.push_back({"Change disc", "", "Choose a disc image.", RequestType(Action::PickDisc)});
    rows.push_back({"Restart game", "", "Reset the console.", RequestType(Action::Restart)});
    rows.push_back(
        {"Manage saves", "", "Review and delete saved states.", RequestType(Action::DeleteState)});
    rows.push_back({"Current state slot", std::to_string(ctx.selected_slot),
                    "Choose the destination for Save state.", RequestType(Action::SelectSlot)});
    if (ctx.multiple_discs)
      rows.push_back({"Next disc", "", "Switch to the next disc in the playlist.",
                      RequestType(Action::ChangeDisc)});
    rows.push_back({"Memory card manager", "", "Manage GameCube memory cards.",
                    RequestType(Action::MemoryCards)});
    rows.push_back({"Hotkeys", "", "Configure emulator shortcuts.", RequestType(Action::Hotkeys)});
  }
  const char* pages[] = {"Interface", "Video", "Audio", "Controllers", "System"};
  const auto& settings = GameMenuSettings::GetSettings();
  for (size_t i = 0; i < settings.size(); ++i)
  {
    const auto& s = settings[i];
    if (s.page != pages[tab])
      continue;
    const auto value = s.get();
    rows.push_back({s.title, GameMenuSettings::ValueLabel(s, value),
                    (s.live ? "" : "Next game  /  ") + s.hint, RequestType(i, value), true,
                    s.kind == GameMenuSettings::SettingKind::Toggle});
  }
  switch (tab)
  {
  case 0:
    pane(MenuPane::General, "Emulation preferences", "Speed, updates and general preferences.");
    pane(MenuPane::Interface, "Interface", "Appearance, language and window behavior.");
    pane(MenuPane::OnScreenDisplay, "On-screen display", "Messages, metrics and overlays.");
    pane(MenuPane::Paths, "Paths", "Game directories and storage locations.");
    break;
  case 1:
    pane(MenuPane::Graphics, "Graphics settings",
         "Backend, enhancements, hacks and advanced graphics.");
    break;
  case 2:
    pane(MenuPane::Audio, "Audio settings", "Audio backend, latency and processing.");
    break;
  case 3:
    pane(MenuPane::Controllers, "Configure buttons and devices",
         "Port mappings, accessories and profiles.");
    break;
  case 4:
    pane(MenuPane::GameCube, "GameCube hardware", "Language, memory cards and expansion devices.");
    pane(MenuPane::Wii, "Wii hardware", "System settings and accessories.");
    pane(MenuPane::Triforce, "Triforce", "Arcade hardware options.");
    pane(MenuPane::Advanced, "Advanced", "CPU, memory and timing options.");
    break;
  }
  return rows;
}
}  // namespace

void GameMenu::Open(const GameMenuContext& context)
{
  {
    std::lock_guard lock(m_mutex);
    m_context = context;
    m_opened = true;
    m_suspended = false;
    m_back = false;
    m_requests.clear();
  }
  m_open = true;
}

void GameMenu::Close()
{
  m_open = false;
}

void GameMenu::SetContext(const GameMenuContext& context)
{
  std::lock_guard lock(m_mutex);
  m_context = context;
}

void GameMenu::SetPad(const GameMenuPad& pad)
{
  std::lock_guard lock(m_mutex);
  m_pad = pad;
}

GameMenuPad GameMenu::GetPad() const
{
  std::lock_guard lock(m_mutex);
  return m_pad;
}

std::vector<GameMenuRequest> GameMenu::TakeRequests()
{
  std::lock_guard lock(m_mutex);
  return std::exchange(m_requests, {});
}

void GameMenu::Request(GameMenuRequest request)
{
  m_suspended = true;
  std::lock_guard lock(m_mutex);
  m_requests.push_back(std::move(request));
}

void GameMenu::LoadFonts(const std::string& directory)
{
  m_text_font = m_caption_font = nullptr;
  m_tab = 0;
  m_rows.fill(0);
  m_scroll.fill(0);
  ImGuiIO& io = ImGui::GetIO();
  const std::string text = directory + "RobotoCondensed-Regular.ttf";
  const std::string icons = directory + "font_awesome_6_1_1_solid.min.otf";
  const std::string caption = directory + "Roboto-Medium.ttf";
  if (File::Exists(text))
  {
    m_text_font = io.Fonts->AddFontFromFileTTF(text.c_str());
    if (m_text_font && File::Exists(icons))
    {
      ImFontConfig merge;
      merge.MergeMode = true;
      io.Fonts->AddFontFromFileTTF(icons.c_str(), 0.0f, &merge);
    }
  }
  if (File::Exists(caption))
    m_caption_font = io.Fonts->AddFontFromFileTTF(caption.c_str());
}

void GameMenu::Draw(float scale, AbstractTexture* logo)
{
  if (!m_open)
    return;

  GameMenuContext ctx;
  GameMenuPad pad;
  {
    std::lock_guard lock(m_mutex);
    ctx = m_context;
    pad = m_pad;
    if (std::exchange(m_opened, false))
    {
      m_root = 0;
      m_page = Page::Main;
      m_wait_release = true;
    }
  }

  const int wheel = m_wheel.exchange(0);
  const auto& io = ImGui::GetIO();
  const bool blocked = m_suspended || m_wait_release;
  if (blocked)
  {
    m_wait_release = m_suspended || pad.AnyHeld() || ImGui::IsKeyDown(ImGuiKey_Escape) ||
                     ImGui::IsKeyDown(ImGuiKey_Enter) || ImGui::IsKeyDown(ImGuiKey_KeypadEnter);
  }
  auto key = [&](ImGuiKey k) { return !blocked && ImGui::IsKeyPressed(k, false); };
  const auto prev = std::exchange(m_previous, pad);
  bool accept =
      key(ImGuiKey_Enter) || key(ImGuiKey_KeypadEnter) || (!blocked && pad.accept && !prev.accept);
  const bool back =
      m_back.exchange(false) || key(ImGuiKey_Escape) || (!blocked && pad.cancel && !prev.cancel);
  const bool neutral = !blocked && !prev.up && !prev.down && !prev.left && !prev.right;
  int move = (key(ImGuiKey_DownArrow) || (neutral && pad.down)) -
             (key(ImGuiKey_UpArrow) || (neutral && pad.up));
  int step = (key(ImGuiKey_RightArrow) || (neutral && pad.right)) -
             (key(ImGuiKey_LeftArrow) || (neutral && pad.left));
  const int tab_step = (key(ImGuiKey_PageDown) || (!blocked && pad.page_next && !prev.page_next)) -
                       (key(ImGuiKey_PageUp) || (!blocked && pad.page_prev && !prev.page_prev));
  if (back && !m_suspended)
  {
    switch (m_page)
    {
    case Page::Main:
      Request(RequestType(Action::Resume));
      break;
    case Page::Delete:
      m_page = Page::ManageSaves;
      break;
    case Page::Restart:
    case Page::ManageSaves:
      m_page = Page::Settings;
      break;
    default:
      m_page = Page::Main;
      break;
    }
    if (!m_open || m_suspended)
      return;
    accept = false;
  }

  const bool wii = Common::Product::IsWii();
  const bool main = m_page == Page::Main;
  const float w = io.DisplaySize.x, h = io.DisplaySize.y;
  const bool two = !main && w >= 1100 && w / h > 1.36f;
  const float width = main ? 438.f : two ? 1438.f : 966.f;
  const float s =
      std::min({std::max(1.f, scale) * std::max(1.f, h / 960.f), w / (width + 64), h / 848.f});
  if (s <= 0)
    return;
  auto* draw = ImGui::GetForegroundDrawList();
  Canvas c{draw,
           m_caption_font ? m_caption_font : ImGui::GetFont(),
           s,
           (w - width * s) / 2,
           (h - 792 * s) / 2,
           wii ? IM_COL32(14, 27, 39, 255) : IM_COL32(25, 22, 41, 255),
           wii ? IM_COL32(82, 227, 255, 255) : IM_COL32(180, 131, 255, 255),
           wii ? IM_COL32(174, 227, 255, 255) : IM_COL32(214, 190, 255, 255),
           !blocked};
  draw->AddRectFilled({0, 0}, io.DisplaySize,
                      wii ? IM_COL32(6, 15, 24, 224) : IM_COL32(12, 9, 25, 224));
  const auto tint = c.accent & IM_COL32(255, 255, 255, 36);
  const float grid = 88 * s;
  for (float x = 0; x < w; x += grid)
  {
    draw->AddLine({x, 0}, {x, h}, IM_COL32(210, 224, 255, 9));
    if (wii)
    {
      draw->AddLine({x, 0}, {x + grid, grid}, LINE);
      draw->AddCircleFilled({x + grid, grid}, 3 * s, tint);
    }
  }
  for (float y = 0; y < h; y += grid)
    draw->AddLine({0, y}, {w, y}, IM_COL32(210, 224, 255, 9));

  if (main || two)
  {
    c.Card(438);
    if (logo)
      draw->AddImage(static_cast<ImTextureID>(*logo), c.P(0, 0), c.P(438, 351));
    else
    {
      c.Text(20, 156, 52, ctx.emulator, WHITE, 398, .5f);
      c.Text(20, 210, 25, wii ? "Wii" : "GameCube", c.light, 398, .5f);
    }
    const std::string names[] = {"Resume game", "Save state", "Load state", "Settings",
                                 ctx.launched_by_arcadia ? "Return to library" :
                                                           "Quit " + ctx.emulator};
    const char* icons[] = {"\xef\x85\x84", "\xef\x83\x87", "\xef\x87\x9a", "\xef\x82\x85",
                           "\xef\x81\xa0"};
    if (main)
      m_root = std::clamp(m_root + move, 0, 4);
    c.Box(26, 667, 386, 1, LINE);
    for (int i = 0; i < 5; ++i)
    {
      const float y = 355.f + i * 74.f + (i == 4 ? 22.f : 0.f);
      if (main && c.Click(24, y, 390, 70))
      {
        m_root = i;
        accept = true;
      }
      if (i == m_root)
        c.Box(24, y, 390, 70, tint, 15, c.accent);
      c.Text(46, y + 35, 24, icons[i], i == m_root ? c.accent : SOFT, 30, .5f, m_text_font);
      c.Text(94, y + 35, 25, names[i], WHITE, 272);
      if (i == 3 || i == 2)
        c.Arrow(378, y + 35, 1);
    }
    if (!ctx.error.empty())
      c.Text(24, 340, 18, ctx.error, c.light, 390, .5f);
    if (main)
    {
      if (accept)
      {
        switch (m_root)
        {
        case 0:
          Request(RequestType(Action::Resume));
          break;
        case 1:
          Request(RequestType(Action::SaveState, ctx.selected_slot));
          break;
        case 2:
          m_page = Page::LoadState;
          m_slot = ctx.selected_slot - 1;
          break;
        case 3:
          m_page = Page::Settings;
          break;
        case 4:
          Request(RequestType(Action::ReturnToLibrary));
          break;
        }
      }
      return;
    }
    c.origin += 472 * s;
  }

  c.Card(966);
  const bool settings = m_page == Page::Settings;
  const bool confirm = m_page == Page::Delete || m_page == Page::Restart;
  const bool slots_page = m_page == Page::LoadState || m_page == Page::ManageSaves;
  const std::string title =
      settings                    ? "Settings" :
      m_page == Page::LoadState   ? "Load state" :
      m_page == Page::ManageSaves ? "Manage saves" :
      m_page == Page::Restart     ? "Restart game?" :
                                    fmt::format("Delete state in slot {}?", m_slot + 1);
  c.Box(40, 1, 154, 3, c.accent, 1);
  c.Text(40, 60, 34, settings ? "\xef\x82\x85" : "\xef\x83\x87", c.accent, 42, .5f, m_text_font);
  c.Text(100, 60, 40, title, WHITE, 746);
  c.Box(882, 37, 45, 45, IM_COL32(0, 0, 0, 60), 22, LINE);
  for (int i : {-1, 1})
    draw->AddLine(c.P(897, 60 - 8.f * i), c.P(912, 60 + 8.f * i), WHITE, 2 * s);
  if (c.Click(882, 37, 45, 45))
  {
    Request(RequestType(Action::Resume));
    return;
  }
  c.Box(0, 120, 966, 1, LINE);
  const char* tabs[] = {"General", "Video", "Audio", "Controllers", wii ? "Wii" : "GameCube"};
  std::vector<Row> rows;
  if (settings)
  {
    m_tab = (m_tab + tab_step + 5) % 5;
    for (int i = 0; i < 5; ++i)
    {
      float x = 13.f + 188.f * i;
      if (c.Click(x, 120, 188, 74))
        m_tab = i;
      const auto color = i == m_tab ? c.accent : SOFT;
      const float label_width = c.font->CalcTextSizeA(21 * s, 10000, 0, tabs[i]).x / s;
      c.Symbol(i, x + 78 - label_width * .5f, 157, color);
      c.Text(x + 16, 157, 21, tabs[i], color, 188, .5f);
      if (i == m_tab)
        c.Box(x + 18, 191, 152, 3, c.accent);
    }
    rows = SettingsRows(m_tab, ctx);
  }
  else if (slots_page)
  {
    for (size_t i = 0; i < ctx.slot_dates.size(); ++i)
    {
      const auto& date = ctx.slot_dates[i];
      const auto action = m_page == Page::LoadState ? Action::LoadState : Action::DeleteState;
      rows.push_back({fmt::format("Slot {}", i + 1), date.empty() ? "Empty" : date,
                      action == Action::LoadState ? "Load this state." : "Delete this state.",
                      RequestType(action, static_cast<int>(i) + 1), !date.empty()});
    }
  }
  else
  {
    rows.push_back({"Cancel", "", "Keep playing.", RequestType(Action::Resume)});
    rows.push_back({m_page == Page::Restart ? "Restart game" : "Delete state", "",
                    "This cannot be undone.",
                    m_page == Page::Restart ? RequestType(Action::Restart) :
                                              RequestType(Action::DeleteState, m_slot + 1)});
  }
  if (rows.empty())
    return;
  int& index = settings ? m_rows[m_tab] : confirm ? m_confirm : m_slot;
  int dummy = 0;
  int& first = settings ? m_scroll[m_tab] : confirm ? dummy : m_slot_scroll;
  const int count = static_cast<int>(rows.size());
  if (!blocked && wheel != 0)
    move = wheel > 0 ? -1 : 1;
  index = std::clamp(index, 0, count - 1);
  if (move || !rows[index].enabled)
  {
    int next = index + move;
    int dir = move ? move : 1;
    while (next >= 0 && next < count && !rows[next].enabled)
      next += dir;
    if (next >= 0 && next < count)
      index = next;
    else if (!rows[index].enabled)
      while (index > 0 && !rows[index].enabled)
        --index;
  }
  constexpr int visible = 6;
  first = std::clamp(first, std::max(0, index - visible + 1),
                     std::min(index, std::max(0, count - visible)));
  const char* groups[] = {"GAME SESSION", "DISPLAY", "SOUND", "INPUT DEVICES", "HARDWARE"};
  const char* group = settings ? groups[m_tab] : confirm ? "CONFIRM ACTION" : "STATE SLOTS";
  if (settings && m_tab == 0 && index >= 3)
    group = index < 7 ? "SAVES & STORAGE" : "PREFERENCES";
  c.Text(38, 226, 17, group, c.light, 635);
  c.Text(760, 226, 17, fmt::format("{} / {}", index + 1, count), SOFT, 165, 1);
  c.Box(38, 251, 890, 65.f * std::min(visible, count), IM_COL32(255, 255, 255, 6), 15, LINE);
  for (int i = first; i < std::min(first + visible, count); ++i)
  {
    const Row& row = rows[i];
    float y = 251.f + 65.f * (i - first);
    if (row.enabled && c.Click(38, y, 890, 65))
    {
      index = i;
      accept = true;
      if (!row.value.empty() && !slots_page && !row.toggle && c.Click(495, y, 100, 65))
        step = -1;
    }
    if (i == index && row.enabled)
      c.Box(38, y, 890, 65, tint, 13, c.accent);
    else if (i > first)
      c.Box(55, y, 848, 1, LINE);
    if (settings)
      c.Symbol(m_tab, 74, y + 32, i == index ? c.accent : SOFT);
    c.Text(settings ? 102.f : 64.f, y + 32, 23, row.title, row.enabled ? WHITE : SOFT, 395);
    if (row.toggle)
    {
      bool on = row.value == "On";
      c.Text(700, y + 32, 21, row.value, WHITE, 116, 1);
      c.Box(839, y + 18, 53, 29, on ? c.accent : SOFT, 15);
      draw->AddCircleFilled(c.P(on ? 877 : 854, y + 32), 11 * s, c.panel);
    }
    else if (row.value.empty())
      c.Arrow(882, y + 32, 1);
    else if (slots_page)
      c.Text(490, y + 32, 21, row.value, row.enabled ? WHITE : SOFT, 400, 1);
    else
    {
      c.Arrow(550, y + 32, -1);
      c.Arrow(882, y + 32, 1);
      c.Text(569, y + 32, 22, row.value, WHITE, 295, .5f);
    }
  }
  const auto& chosen = rows[index];
  c.Text(38, 679, 19,
         ctx.error.empty() ? chosen.enabled ? chosen.hint : "No state saved." : ctx.error, c.light,
         890);
  c.Box(0, 716, 966, 1, LINE);
  if (settings)
    c.Text(38, 754, 20, "LB / RB    Tabs", SOFT, 240);
  c.Text(400, 754, 20, "D-pad   Navigate", SOFT, 181, 1);
  c.draw->AddCircleFilled(c.P(632, 754), 15 * s, c.accent);
  c.Text(616, 754, 19, "A", c.panel, 32, .5f);
  c.Text(658, 754, 20, "Select", WHITE, 105);
  c.draw->AddCircle(c.P(814, 754), 15 * s, SOFT, 24, 1.6f * s);
  c.Text(798, 754, 19, "B", WHITE, 32, .5f);
  c.Text(840, 754, 20, "Back", WHITE, 80);
  if (!chosen.enabled || (!accept && !step))
    return;
  auto request = chosen.request;
  if (request.action == Action::ChangeSetting)
  {
    const auto& setting = GameMenuSettings::GetSettings()[request.setting];
    request.value = GameMenuSettings::StepValue(setting, request.value, step ? step : 1);
  }
  else if (request.action == Action::SelectSlot)
    request.slot = std::clamp(ctx.selected_slot + (step ? step : 1), 1,
                              static_cast<int>(ctx.slot_dates.size()));
  else if (!accept)
    return;
  else if (confirm)
  {
    m_page = m_page == Page::Restart ? Page::Settings : Page::ManageSaves;
    if (index == 0)
      return;
  }
  else if (request.action == Action::Restart || request.action == Action::DeleteState)
  {
    if (settings && request.action == Action::DeleteState)
    {
      m_page = Page::ManageSaves;
      m_slot = ctx.selected_slot - 1;
    }
    else
    {
      m_confirm = 0;
      m_page = settings ? Page::Restart : Page::Delete;
    }
    return;
  }
  Request(std::move(request));
}
}  // namespace VideoCommon
