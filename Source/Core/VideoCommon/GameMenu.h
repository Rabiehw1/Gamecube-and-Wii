// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified by Gekko and Broadway contributors on 2026-12-18 for the themed in-game menus.

// The menu only draws and reports what was chosen. The host (DolphinQt's
// GameMenuHost) opens and closes it, pauses the game, feeds controller input,
// keeps the picture redrawn while paused and carries out each request.
//
// Threads: Open, Close, SetContext, SetPad and TakeRequests are called from the
// host; LoadFonts and Draw from the video thread with the ImGui lock held.

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

struct ImFont;
class AbstractTexture;

namespace VideoCommon
{
enum class GameMenuAction
{
  Resume,
  SaveState,
  LoadState,
  DeleteState,
  Screenshot,
  Restart,
  ChangeDisc,
  ReturnToLibrary,
  ChangeSetting,
  SelectSlot,
  NativePane,
  Hotkeys,
  MemoryCards,
  PickDisc,
};

enum class MenuPane
{
  General,
  Graphics,
  Controllers,
  Interface,
  OnScreenDisplay,
  Audio,
  Paths,
  GameCube,
  Wii,
  Triforce,
  Advanced
};

struct GameMenuRequest
{
  GameMenuRequest() = default;
  explicit GameMenuRequest(GameMenuAction action_, int slot_ = 0) : action(action_), slot(slot_) {}
  GameMenuRequest(size_t setting_, std::string value_)
      : action(GameMenuAction::ChangeSetting), setting(setting_), value(std::move(value_))
  {
  }

  GameMenuAction action = GameMenuAction::Resume;
  int slot = 0;        // LoadState, DeleteState
  size_t setting = 0;  // ChangeSetting: index in GameMenuSettings::GetSettings()
  std::string value;   // ChangeSetting
};

// What the tiles and pages show; refreshed by the host.
struct GameMenuContext
{
  std::string error;
  std::string emulator;                 // "Gekko" or "Broadway"
  bool launched_by_arcadia = false;     // caption and footer label
  bool multiple_discs = false;          // Change disc
  int selected_slot = 1;                // Save state
  std::vector<std::string> slot_dates;  // save-state dates by slot - 1, empty when unused
};

// Controller buttons currently held, from every connected gamepad.
struct GameMenuPad
{
  bool up = false, down = false, left = false, right = false;
  bool accept = false;                        // A
  bool cancel = false;                        // B
  bool page_prev = false, page_next = false;  // LB, RB
  bool guide = false;                         // opens and closes the menu; not fed to it

  bool AnyHeld() const
  {
    return up || down || left || right || accept || cancel || page_prev || page_next || guide;
  }
};

class GameMenu
{
public:
  void Open(const GameMenuContext& context);
  void Close();
  bool IsOpen() const { return m_open.load(); }
  void SetContext(const GameMenuContext& context);
  void SetPad(const GameMenuPad& pad);
  GameMenuPad GetPad() const;
  std::vector<GameMenuRequest> TakeRequests();

  // Adds the menu's fonts from `directory` to the ImGui font atlas.
  void LoadFonts(const std::string& directory);
  // Lays out one frame inside the current ImGui frame. `scale` is the interface scale.
  void Draw(float scale, AbstractTexture* logo);
  void Scroll(int delta) { m_wheel = delta; }
  void Back() { m_back = true; }
  void Suspend(bool value) { m_suspended = value; }

private:
  enum class Page
  {
    Main,
    Settings,
    LoadState,
    ManageSaves,
    Restart,
    Delete,
  };
  void Request(GameMenuRequest request);
  std::atomic<int> m_wheel{0};
  std::atomic<bool> m_back{false};
  std::atomic<bool> m_suspended{false};
  std::atomic<bool> m_open{false};
  mutable std::mutex m_mutex;  // m_context, m_pad, m_requests, m_opened
  GameMenuContext m_context;
  GameMenuPad m_pad;
  std::vector<GameMenuRequest> m_requests;
  bool m_opened = false;  // set by Open, consumed by the next Draw

  // Video thread only.
  Page m_page = Page::Main;
  bool m_wait_release = true;
  int m_root = 0;
  int m_tab = 0;
  std::array<int, 5> m_rows{};
  std::array<int, 5> m_scroll{};
  int m_slot = 0;
  int m_slot_scroll = 0;
  int m_confirm = 0;
  GameMenuPad m_previous{};
  ImFont* m_text_font = nullptr;
  ImFont* m_caption_font = nullptr;
};

extern GameMenu g_game_menu;
}  // namespace VideoCommon
