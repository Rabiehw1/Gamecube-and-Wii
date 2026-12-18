// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

// The main page is the Arcadia game menu as Coppermine builds it
// (ui/xui/popup-menu.cc, RootPopupMenu): a 720-pixel cream card; "Game menu" in
// Roboto Condensed 26; the "ARCADIA / ..." caption; tiles in Roboto Condensed 34
// with Font Awesome icons, 1.85 lines tall: Resume game; Save state, Load state;
// Controllers, Settings; Change disc, Screenshot; Restart game, Manage saves;
// and, below a rule, a borderless blue "Return to library". Tiles that don't
// apply are greyed out, never removed.

#include "VideoCommon/GameMenu.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include <fmt/format.h>
#include <imgui.h>
#include <imgui_internal.h>

#include "Common/FileUtil.h"
#include "Core/GameMenuSettings.h"

namespace VideoCommon
{
GameMenu g_game_menu;

namespace
{
// Font Awesome 6 code points, as Coppermine's menu uses them (IconsFontAwesome6.h).
constexpr const char* ICON_CIRCLE_PLAY = "\xef\x85\x84";        // U+F144
constexpr const char* ICON_DOWNLOAD = "\xef\x80\x99";           // U+F019
constexpr const char* ICON_CLOCK_ROTATE_LEFT = "\xef\x87\x9a";  // U+F1DA
constexpr const char* ICON_GAMEPAD = "\xef\x84\x9b";            // U+F11B
constexpr const char* ICON_GEARS = "\xef\x82\x85";              // U+F085
constexpr const char* ICON_COMPACT_DISC = "\xef\x94\x9f";       // U+F51F
constexpr const char* ICON_CAMERA = "\xef\x80\xb0";             // U+F030
constexpr const char* ICON_ARROWS_ROTATE = "\xef\x80\xa1";      // U+F021
constexpr const char* ICON_FLOPPY_DISK = "\xef\x83\x87";        // U+F0C7
constexpr const char* ICON_ARROW_LEFT = "\xef\x81\xa0";         // U+F060

constexpr ImU32 BLUE = IM_COL32(15, 35, 173, 255);
constexpr ImU32 PAPER = IM_COL32(249, 246, 241, 255);
constexpr ImU32 INK = IM_COL32(24, 24, 25, 255);
constexpr ImU32 BORDER = IM_COL32(179, 174, 165, 255);
constexpr ImU32 HOVER = IM_COL32(226, 231, 252, 255);
constexpr ImU32 DISABLED_TEXT = IM_COL32(160, 156, 150, 255);
constexpr ImU32 DIM = IM_COL32(0, 0, 0, 90);
const ImVec4 GREY(0.4f, 0.4f, 0.4f, 1.0f);

constexpr float CARD_WIDTH = 720.0f;
constexpr float TITLE_SIZE = 26.0f;
constexpr float TILE_SIZE = 34.0f;
constexpr float CAPTION_SIZE = 16.0f;
constexpr float ROW_SIZE = 24.0f;
constexpr float HINT_SIZE = 18.0f;
constexpr float TILE_LINES = 1.85f;

constexpr ImGuiKey CANCEL_KEYS[] = {ImGuiKey_Escape, ImGuiKey_GamepadFaceRight};
constexpr ImGuiKey HELD_KEYS[] = {ImGuiKey_Escape, ImGuiKey_GamepadFaceRight,
                                  ImGuiKey_GamepadFaceDown, ImGuiKey_Enter, ImGuiKey_Space};

std::string Upper(std::string text)
{
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
  return text;
}

bool Pressed(ImGuiKey keyboard, ImGuiKey gamepad, bool repeat = true)
{
  return ImGui::IsKeyPressed(keyboard, repeat) || ImGui::IsKeyPressed(gamepad, repeat);
}

// The pages of the Settings screen, in the order the settings list them.
std::vector<std::string> SettingsPages()
{
  std::vector<std::string> pages;
  for (const GameMenuSettings::Setting& setting : GameMenuSettings::GetSettings())
  {
    if (std::find(pages.begin(), pages.end(), setting.page) == pages.end())
      pages.push_back(setting.page);
  }
  return pages;
}

bool IsClosingAction(GameMenuAction action)
{
  return action != GameMenuAction::ChangeSetting && action != GameMenuAction::DeleteState;
}
}  // namespace

void GameMenu::Open(const GameMenuContext& context)
{
  {
    std::lock_guard lock(m_mutex);
    m_context = context;
    m_opened = true;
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
  if (IsClosingAction(request.action))
    m_open = false;
  std::lock_guard lock(m_mutex);
  m_requests.push_back(std::move(request));
}

void GameMenu::LoadFonts(const std::string& directory)
{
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

void GameMenu::FeedPad()
{
  GameMenuPad pad;
  {
    std::lock_guard lock(m_mutex);
    pad = m_pad;
  }
  ImGuiIO& io = ImGui::GetIO();
  io.AddKeyEvent(ImGuiKey_GamepadDpadUp, pad.up);
  io.AddKeyEvent(ImGuiKey_GamepadDpadDown, pad.down);
  io.AddKeyEvent(ImGuiKey_GamepadDpadLeft, pad.left);
  io.AddKeyEvent(ImGuiKey_GamepadDpadRight, pad.right);
  io.AddKeyEvent(ImGuiKey_GamepadFaceDown, pad.accept);
  io.AddKeyEvent(ImGuiKey_GamepadFaceRight, pad.cancel);
  io.AddKeyEvent(ImGuiKey_GamepadL1, pad.page_prev);
  io.AddKeyEvent(ImGuiKey_GamepadR1, pad.page_next);
}

bool GameMenu::CancelPressed()
{
  if (m_wait_release)
    return false;
  for (const ImGuiKey key : CANCEL_KEYS)
  {
    if (ImGui::IsKeyPressed(key, false))
      return true;
  }
  return false;
}

void GameMenu::ShowPage(Page page)
{
  m_page = page;
  m_refocus = true;
  m_confirm_slot = 0;
  m_notice.clear();
}

void GameMenu::Draw(float scale)
{
  ImGuiIO& io = ImGui::GetIO();
  bool opened;
  {
    std::lock_guard lock(m_mutex);
    opened = std::exchange(m_opened, false);
  }

  if (!m_open)
  {
    if (m_was_drawing)
    {
      // Let go of the controller keys and hand keyboard and gamepad back.
      SetPad({});
      FeedPad();
      io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
      io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
      m_was_drawing = false;
    }
    return;
  }

  if (opened)
  {
    ShowPage(Page::Main);
    m_wait_release = true;
  }
  m_was_drawing = true;
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
  FeedPad();

  if (m_wait_release && std::none_of(std::begin(HELD_KEYS), std::end(HELD_KEYS),
                                     [](ImGuiKey key) { return ImGui::IsKeyDown(key); }))
  {
    m_wait_release = false;
  }

  ImGui::GetBackgroundDrawList()->AddRectFilled(ImVec2(0, 0), io.DisplaySize, DIM);

  const float width = std::max(1.0f, std::min(CARD_WIDTH * scale, io.DisplaySize.x - 16.0f));
  ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                          ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  ImGui::SetNextWindowSize(ImVec2(width, 0.0f), ImGuiCond_Always);
  if (m_refocus)
    ImGui::SetNextWindowFocus();

  ImGui::PushStyleColor(ImGuiCol_WindowBg, PAPER);
  ImGui::PushStyleColor(ImGuiCol_Text, INK);
  ImGui::PushStyleColor(ImGuiCol_Separator, BORDER);
  ImGui::PushStyleColor(ImGuiCol_Border, BORDER);
  ImGui::PushStyleColor(ImGuiCol_NavCursor, BLUE);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 8.0f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 6.0f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f * scale, 12.0f * scale));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f * scale, 8.0f * scale));
  ImGui::PushFont(m_text_font, ROW_SIZE);

  constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                     ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                                     ImGuiWindowFlags_AlwaysAutoResize |
                                     ImGuiWindowFlags_NoSavedSettings;
  if (ImGui::Begin("##arcadia-game-menu", nullptr, flags))
  {
    switch (m_page)
    {
    case Page::Main:
      DrawMain();
      break;
    case Page::Settings:
      DrawSettings();
      break;
    case Page::LoadState:
      DrawSlots(false);
      break;
    case Page::ManageSaves:
      DrawSlots(true);
      break;
    }
  }
  ImGui::End();

  ImGui::PopFont();
  ImGui::PopStyleVar(4);
  ImGui::PopStyleColor(5);
}

void GameMenu::Header(const char* title)
{
  ImGui::PushFont(m_text_font, TITLE_SIZE);
  ImGui::TextUnformatted(title);
  ImGui::PopFont();
  ImGui::SameLine();
  const float close_width = ImGui::CalcTextSize("x").x + 2.0f * ImGui::GetStyle().FramePadding.x;
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                       std::max(0.0f, ImGui::GetContentRegionAvail().x - close_width));
  ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
  ImGui::PushStyleColor(ImGuiCol_Button, PAPER);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, HOVER);
  if (ImGui::Button("x##close-game-menu"))
    Request(GameMenuRequest(GameMenuAction::Resume));
  ImGui::PopStyleColor(2);
  ImGui::PopItemFlag();

  GameMenuContext context;
  {
    std::lock_guard lock(m_mutex);
    context = m_context;
  }
  const std::string name = Upper(context.emulator);
  ImGui::PushFont(m_caption_font ? m_caption_font : m_text_font, CAPTION_SIZE);
  ImGui::TextColored(GREY, "%s",
                     context.launched_by_arcadia ? ("ARCADIA / " + name).c_str() : name.c_str());
  ImGui::PopFont();
}

bool GameMenu::Tile(const char* label, float width, float height, bool footer)
{
  const bool focused = ImGui::GetCurrentContext()->NavId == ImGui::GetID(label);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, footer ? 0.0f : 1.0f);
  ImGui::PushStyleColor(ImGuiCol_Border, BORDER);
  ImGui::PushStyleColor(ImGuiCol_Button, focused ? BLUE : PAPER);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, focused ? BLUE : HOVER);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, BLUE);
  ImGui::PushStyleColor(ImGuiCol_Text, focused ? IM_COL32_WHITE : footer ? BLUE : INK);
  ImGui::PushStyleColor(ImGuiCol_TextDisabled, DISABLED_TEXT);
  const bool pressed = ImGui::Button(label, ImVec2(width, height));
  ImGui::PopStyleColor(6);
  ImGui::PopStyleVar();
  return pressed;
}

void GameMenu::DrawMain()
{
  Header("Game menu");

  GameMenuContext context;
  {
    std::lock_guard lock(m_mutex);
    context = m_context;
  }

  const float panel = ImGui::GetContentRegionAvail().x;
  const float half = (panel - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
  ImGui::PushFont(m_text_font, TILE_SIZE);
  const float height = ImGui::GetTextLineHeightWithSpacing() * TILE_LINES;

  auto label = [](const char* icon, const char* text) { return fmt::format("{}  {}", icon, text); };

  if (m_refocus)
  {
    ImGui::SetKeyboardFocusHere();
    ImGui::SetNavCursorVisibleAfterMove();
    m_refocus = false;
  }
  if (Tile(label(ICON_CIRCLE_PLAY, "Resume game").c_str(), panel, height))
    Request(GameMenuRequest(GameMenuAction::Resume));
  if (Tile(label(ICON_DOWNLOAD, "Save state").c_str(), half, height))
    Request(GameMenuRequest(GameMenuAction::SaveState, context.selected_slot));
  ImGui::SameLine();
  if (Tile(label(ICON_CLOCK_ROTATE_LEFT, "Load state").c_str(), half, height))
    ShowPage(Page::LoadState);
  if (Tile(label(ICON_GAMEPAD, "Controllers").c_str(), half, height))
  {
    const auto pages = SettingsPages();
    const auto at = std::find(pages.begin(), pages.end(), "Controllers");
    m_settings_page = at == pages.end() ? 0 : static_cast<int>(at - pages.begin());
    m_settings_row = 0;
    ShowPage(Page::Settings);
  }
  ImGui::SameLine();
  if (Tile(label(ICON_GEARS, "Settings").c_str(), half, height))
  {
    m_settings_row = 0;
    ShowPage(Page::Settings);
  }
  ImGui::BeginDisabled(!context.multiple_discs);
  if (Tile(label(ICON_COMPACT_DISC, "Change disc").c_str(), half, height))
    Request(GameMenuRequest(GameMenuAction::ChangeDisc));
  ImGui::EndDisabled();
  ImGui::SameLine();
  if (Tile(label(ICON_CAMERA, "Screenshot").c_str(), half, height))
    Request(GameMenuRequest(GameMenuAction::Screenshot));
  if (Tile(label(ICON_ARROWS_ROTATE, "Restart game").c_str(), half, height))
    Request(GameMenuRequest(GameMenuAction::Restart));
  ImGui::SameLine();
  if (Tile(label(ICON_FLOPPY_DISK, "Manage saves").c_str(), half, height))
    ShowPage(Page::ManageSaves);

  ImGui::Spacing();
  ImGui::Separator();
  const std::string quit =
      context.launched_by_arcadia ? "Return to library" : "Quit " + context.emulator;
  if (Tile(label(ICON_ARROW_LEFT, quit.c_str()).c_str(), panel, height, true))
    Request(GameMenuRequest(GameMenuAction::ReturnToLibrary));
  ImGui::PopFont();

  if (CancelPressed())
    Request(GameMenuRequest(GameMenuAction::Resume));
}

bool GameMenu::Row(const char* id, const std::string& title, const std::string& value, float width,
                   float height, bool enabled, bool adjustable)
{
  const ImVec2 start = ImGui::GetCursorScreenPos();
  const bool focused = ImGui::GetCurrentContext()->NavId == ImGui::GetID(id);
  ImGui::PushStyleColor(ImGuiCol_Header, BLUE);
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, focused ? BLUE : HOVER);
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, BLUE);
  ImGui::BeginDisabled(!enabled);
  const bool pressed =
      ImGui::Selectable(id, focused, ImGuiSelectableFlags_None, ImVec2(width, height));
  ImGui::EndDisabled();
  ImGui::PopStyleColor(3);

  const ImU32 text = !enabled ? DISABLED_TEXT : focused ? IM_COL32_WHITE : INK;
  const ImU32 accent = !enabled ? DISABLED_TEXT : focused ? IM_COL32_WHITE : BLUE;
  const float pad = ImGui::GetStyle().FramePadding.x;
  const float y = start.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
  ImDrawList* draw = ImGui::GetWindowDrawList();
  draw->AddText(ImVec2(start.x + pad, y), text, title.c_str());
  if (!value.empty())
  {
    const std::string shown =
        focused && adjustable ? "\xe2\x80\xb9  " + value + "  \xe2\x80\xba" : value;
    const float value_width = ImGui::CalcTextSize(shown.c_str()).x;
    draw->AddText(ImVec2(start.x + width - pad - value_width, y), accent, shown.c_str());
  }
  return pressed;
}

void GameMenu::DrawSettings()
{
  const auto& settings = GameMenuSettings::GetSettings();
  const auto pages = SettingsPages();
  if (pages.empty())
  {
    ShowPage(Page::Main);
    return;
  }

  const bool page_prev = Pressed(ImGuiKey_PageUp, ImGuiKey_GamepadL1, false);
  if (page_prev || Pressed(ImGuiKey_PageDown, ImGuiKey_GamepadR1, false))
  {
    const int count = static_cast<int>(pages.size());
    const int step = page_prev ? -1 : 1;
    m_settings_page = ((m_settings_page + step) % count + count) % count;
    m_settings_row = 0;
    m_refocus = true;
  }
  m_settings_page = std::clamp(m_settings_page, 0, static_cast<int>(pages.size()) - 1);
  const std::string& page = pages[m_settings_page];

  const std::string title = fmt::format("{}   ({} of {})", page, m_settings_page + 1, pages.size());
  Header(title.c_str());
  ImGui::PushFont(m_text_font, HINT_SIZE);
  ImGui::TextColored(GREY, "LB / RB: page    Left / right: change    B: back");
  ImGui::PopFont();
  ImGui::Separator();

  const ImGuiIO& io = ImGui::GetIO();
  const float width = ImGui::GetContentRegionAvail().x;
  const float row_height = ImGui::GetTextLineHeight() * 1.6f;
  const float list_height = std::min(io.DisplaySize.y * 0.55f, row_height * 12.0f);
  const GameMenuSettings::Setting* focused_setting = nullptr;
  std::string focused_note;

  ImGui::BeginChild("##settings-rows", ImVec2(0.0f, list_height), ImGuiChildFlags_NavFlattened);
  int row = 0;
  auto focus_here = [&] {
    if (m_refocus && row == m_settings_row)
    {
      ImGui::SetKeyboardFocusHere();
      ImGui::SetNavCursorVisibleAfterMove();
      m_refocus = false;
    }
  };
  for (size_t index = 0; index < settings.size(); ++index)
  {
    const GameMenuSettings::Setting& setting = settings[index];
    if (setting.page != page)
      continue;
    focus_here();
    const std::string current = setting.get();
    const std::string id = fmt::format("##setting-{}", index);
    const bool pressed =
        Row(id.c_str(), setting.title, GameMenuSettings::ValueLabel(setting, current), width,
            row_height, true, true);
    if (ImGui::IsItemFocused())
    {
      m_settings_row = row;
      focused_setting = &setting;
      int direction = 0;
      if (Pressed(ImGuiKey_LeftArrow, ImGuiKey_GamepadDpadLeft))
        direction = -1;
      else if (Pressed(ImGuiKey_RightArrow, ImGuiKey_GamepadDpadRight) || pressed)
        direction = 1;
      if (direction != 0)
      {
        Request(GameMenuRequest(index, GameMenuSettings::StepValue(setting, current, direction)));
      }
    }
    else if (pressed)
    {
      Request(GameMenuRequest(index, GameMenuSettings::StepValue(setting, current, 1)));
    }
    ++row;
  }

  if (page == "Controllers")
  {
    focus_here();
    if (Row("##configure-buttons", "Configure buttons\xe2\x80\xa6", "", width, row_height, true))
      Request(GameMenuRequest(GameMenuAction::ConfigureButtons));
    if (ImGui::IsItemFocused())
    {
      m_settings_row = row;
      focused_note = "Opens the controller window. The game stays paused.";
    }
    ++row;
  }
  focus_here();
  if (Row("##more-settings", "More settings\xe2\x80\xa6", "", width, row_height, true))
    Request(GameMenuRequest(GameMenuAction::MoreSettings));
  if (ImGui::IsItemFocused())
  {
    m_settings_row = row;
    focused_note = "Every setting, in the settings window. The game stays paused.";
  }
  ImGui::EndChild();

  ImGui::Separator();
  ImGui::PushFont(m_text_font, HINT_SIZE);
  if (focused_setting)
  {
    const std::string when = focused_setting->live ? "Applies now." : "Applies from the next game.";
    focused_note = focused_setting->hint.empty() ? when : focused_setting->hint + " " + when;
  }
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextColored(GREY, "%s", focused_note.empty() ? " " : focused_note.c_str());
  ImGui::PopTextWrapPos();
  ImGui::PopFont();

  if (CancelPressed())
    ShowPage(Page::Main);
}

void GameMenu::DrawSlots(bool deleting)
{
  Header(deleting ? "Manage saves" : "Load state");
  GameMenuContext context;
  {
    std::lock_guard lock(m_mutex);
    context = m_context;
  }
  ImGui::Separator();

  const float width = ImGui::GetContentRegionAvail().x;
  const float row_height = ImGui::GetTextLineHeight() * 1.6f;
  bool any = false;
  for (size_t index = 0; index < context.slot_dates.size(); ++index)
  {
    const int slot = static_cast<int>(index) + 1;
    const bool used = !context.slot_dates[index].empty();
    if (deleting && !used)
      continue;
    any = true;
    if (m_refocus && used)
    {
      ImGui::SetKeyboardFocusHere();
      ImGui::SetNavCursorVisibleAfterMove();
      m_refocus = false;
    }
    const std::string title = fmt::format("Save state, slot {}", slot);
    std::string value = used ? context.slot_dates[index] : "Empty";
    if (deleting && m_confirm_slot == slot)
      value = "Press A again to delete";
    const std::string id = fmt::format("##slot-{}", slot);
    if (Row(id.c_str(), title, value, width, row_height, used))
    {
      if (!deleting)
      {
        Request(GameMenuRequest(GameMenuAction::LoadState, slot));
      }
      else if (m_confirm_slot == slot)
      {
        Request(GameMenuRequest(GameMenuAction::DeleteState, slot));
        m_notice = fmt::format("Deleted the save state in slot {}.", slot);
        m_confirm_slot = 0;
      }
      else
      {
        m_confirm_slot = slot;
      }
    }
  }
  m_refocus = false;

  ImGui::PushFont(m_text_font, HINT_SIZE);
  ImGui::PushTextWrapPos(0.0f);
  if (!any)
    ImGui::TextColored(GREY, "%s", deleting ? "This game has no save states." : "No save states.");
  if (deleting)
  {
    ImGui::TextColored(GREY, "%s",
                       m_notice.empty() ? "Memory card and system saves are kept; manage them "
                                          "with the game closed, in Tools." :
                                          m_notice.c_str());
  }
  ImGui::PopTextWrapPos();
  ImGui::PopFont();

  if (CancelPressed())
    ShowPage(Page::Main);
}
}  // namespace VideoCommon
