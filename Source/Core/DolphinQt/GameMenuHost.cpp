// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified by Gekko and Broadway contributors on 2026-12-18 for the themed in-game menus.

// Modified by Gekko and Broadway contributors on 2026-12-20 for Arcadia TV.
#include "DolphinQt/GameMenuHost.h"
#include "DolphinQt/arcadia_tv.h"
#include "Common/ArcadiaOpening.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string_view>

#include <QTimer>

#include "AudioCommon/AudioCommon.h"
#include "Common/Config/Config.h"
#include "Common/FileUtil.h"
#include "Common/Product.h"
#include "Core/Core.h"
#include "Core/GameMenuSettings.h"
#include "Core/HW/DVD/DVDInterface.h"
#include "Core/State.h"
#include "Core/System.h"
#include "InputCommon/ControllerInterface/ControllerInterface.h"
#include "VideoCommon/AsyncRequests.h"
#include "VideoCommon/GameMenu.h"
#include "VideoCommon/Present.h"

namespace
{
using VideoCommon::g_game_menu;
using VideoCommon::GameMenuAction;

// Redraw interval while the game is paused under the menu.
constexpr int REPAINT_MS = 33;
// Analog stick travel that counts as a direction.
constexpr double STICK_THRESHOLD = 0.5;
// Controller backends with standard gamepad names ("Button A", "Pad N", "Guide").
constexpr std::array<std::string_view, 3> GAMEPAD_SOURCES = {"XInput", "SDL", "WGInput"};

bool Held(const ciface::Core::Device& device, std::string_view name)
{
  const auto* input = device.FindInput(name);
  return input != nullptr && input->GetState() > STICK_THRESHOLD;
}

bool IsGamepad(const ciface::Core::Device& device)
{
  const std::string source = device.GetSource();
  return std::ranges::find(GAMEPAD_SOURCES, source) != GAMEPAD_SOURCES.end();
}
}  // namespace

GameMenuHost::GameMenuHost(Core::System& system, bool launched_by_arcadia, QObject* parent)
    : QObject(parent), m_system(system), m_launched_by_arcadia(launched_by_arcadia),
      m_timer(new QTimer(this))
{
  m_timer->setInterval(REPAINT_MS);
  connect(m_timer, &QTimer::timeout, this, &GameMenuHost::Tick);
  if (arcadia_tv::active())
  {
    auto* poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, [this] {
      const auto state = Core::GetState(m_system);
      const bool ready = state == Core::State::Running || state == Core::State::Paused;
      if (arcadia_tv::take_pause(ready && !ArcadiaOpening::active && !m_resume_pending) &&
          !m_native && !g_game_menu.IsOpen())
        Open();
    });
    poll->start(50);
  }
}

bool GameMenuHost::PollPad()
{
  static bool guide_was_held = false;

  VideoCommon::GameMenuPad pad;
  for (const auto& device : g_controller_interface.GetAllDevices())
  {
    if (!IsGamepad(*device))
      continue;
    pad.up |= Held(*device, "Pad N") || Held(*device, "Left Y+");
    pad.down |= Held(*device, "Pad S") || Held(*device, "Left Y-");
    pad.left |= Held(*device, "Pad W") || Held(*device, "Left X-");
    pad.right |= Held(*device, "Pad E") || Held(*device, "Left X+");
    pad.accept |= Held(*device, "Button A");
    pad.cancel |= Held(*device, "Button B");
    pad.page_prev |= Held(*device, "Shoulder L");
    pad.page_next |= Held(*device, "Shoulder R");
    pad.guide |= Held(*device, "Guide");
  }
  g_game_menu.SetPad(pad);

  const bool pressed = pad.guide && !guide_was_held;
  guide_was_held = pad.guide;
  return pressed;
}

void GameMenuHost::ToggleFromGuide()
{
  if (m_native || m_resume_pending)
    return;
  if (g_game_menu.IsOpen())
    g_game_menu.Back();
  else
    Open();
}

void GameMenuHost::OpenFromKeyboard()
{
  ToggleFromGuide();
}

void GameMenuHost::Open()
{
  const Core::State state = Core::GetState(m_system);
  if (state != Core::State::Running && state != Core::State::Paused)
    return;

  m_pause_owned = state == Core::State::Running;
  if (m_pause_owned)
    Core::SetState(m_system, Core::State::Paused);
  m_resume_pending = false;
  g_game_menu.Open(Context());
  m_timer->start();
}

void GameMenuHost::Close(bool resume)
{
  g_game_menu.Close();
  m_resume_pending = resume && m_pause_owned;
  m_pause_owned = false;
  // Keeps redrawing until the menu is off the screen and the game has resumed.
  m_timer->start();
}

void GameMenuHost::Tick()
{
  const auto state = Core::GetState(m_system);
  if (state == Core::State::Uninitialized || state == Core::State::Stopping)
  {
    m_timer->stop();
    m_save_result.reset();
    m_resume_pending = false;
    g_game_menu.Close();
    return;
  }
  if (m_save_result && m_save_result->load() != 0)
  {
    if (m_save_result->load() > 0)
      Close(true);
    else
    {
      auto context = Context();
      context.error = "Save failed. Check free space and folder permissions.";
      g_game_menu.SetContext(context);
      g_game_menu.Suspend(false);
    }
    m_save_result.reset();
  }
  for (const auto& request : g_game_menu.TakeRequests())
  {
    Handle(request);
    if (!m_save_result)
      g_game_menu.Suspend(false);
  }

  if (g_game_menu.IsOpen())
  {
    Repaint();
    return;
  }

  if (m_resume_pending)
  {
    if (g_game_menu.GetPad().AnyHeld())
    {
      Repaint();
      return;
    }
    m_resume_pending = false;
    if (Core::GetState(m_system) == Core::State::Paused)
    {
      // Clear the overlay even if the guest is idle and has no new picture to present.
      Repaint();
      Core::SetState(m_system, Core::State::Running);
    }
  }
  else if (Core::GetState(m_system) == Core::State::Paused)
  {
    // One more frame without the menu, for a game left paused (settings windows).
    Repaint();
  }
  m_timer->stop();
}

void GameMenuHost::Handle(const VideoCommon::GameMenuRequest& request)
{
  switch (request.action)
  {
  case GameMenuAction::Resume:
    Close(true);
    break;
  case GameMenuAction::SaveState:
    m_save_result = std::make_shared<std::atomic<int>>(0);
    State::SaveWithResult(m_system, static_cast<u32>(request.slot),
                          [result = m_save_result](bool ok) { result->store(ok ? 1 : -1); });
    break;
  case GameMenuAction::LoadState:
    State::Load(m_system, static_cast<u32>(request.slot));
    Close(true);
    break;
  case GameMenuAction::DeleteState:
  {
    const auto file = State::GetSlotFilename(static_cast<u32>(request.slot));
    const bool deleted = File::Delete(file);
    auto context = Context();
    if (!deleted)
      context.error = "Could not delete the selected state.";
    else if (File::Exists(file + ".dtm"))
      File::Delete(file + ".dtm");
    g_game_menu.SetContext(context);
    break;
  }
  case GameMenuAction::SelectSlot:
    State::SetSelectedSlot(static_cast<u32>(request.slot));
    g_game_menu.SetContext(Context());
    break;
  case GameMenuAction::Screenshot:
    // Taken from the next frame the game draws, without the menu.
    Close(true);
    emit ScreenshotRequested();
    break;
  case GameMenuAction::Restart:
    Close(true);
    emit ResetRequested();
    break;
  case GameMenuAction::ChangeDisc:
    m_system.GetDVDInterface().AutoChangeDisc(Core::CPUThreadGuard{m_system});
    Close(true);
    break;
  case GameMenuAction::ReturnToLibrary:
    Close(false);
    emit ReturnToLibraryRequested();
    break;
  case GameMenuAction::ChangeSetting:
  {
    const auto& settings = GameMenuSettings::GetSettings();
    if (request.setting >= settings.size())
      break;
    const GameMenuSettings::Setting& setting = settings[request.setting];
    setting.set(request.value);
    Config::Save();
    if (setting.audio)
      AudioCommon::UpdateSoundStream(m_system);
    break;
  }
  case GameMenuAction::NativePane:
  case GameMenuAction::Hotkeys:
  case GameMenuAction::MemoryCards:
  case GameMenuAction::PickDisc:
    m_native = true;
    if (request.action == GameMenuAction::NativePane)
      emit NativePaneRequested(request.slot);
    else if (request.action == GameMenuAction::Hotkeys)
      emit HotkeysRequested();
    else if (request.action == GameMenuAction::MemoryCards)
      emit MemoryCardsRequested();
    else
      emit PickDiscRequested();
    m_native = false;
    Config::Save();
    if (g_game_menu.IsOpen())
      g_game_menu.SetContext(Context());
    break;
  }
}

void GameMenuHost::Repaint()
{
  // Presenting belongs to the video thread. Queue it from the CPU thread, which
  // runs jobs while paused: in dual core the GPU thread picks the event up, in
  // single core the CPU thread is the video thread and presents straight away.
  Core::RunOnCPUThread(m_system, [] {
    AsyncRequests::GetInstance()->PushEvent([] {
      if (g_presenter)
        g_presenter->Present();
    });
  });
}

VideoCommon::GameMenuContext GameMenuHost::Context() const
{
  VideoCommon::GameMenuContext context;
  context.emulator = Common::Product::Name();
  context.launched_by_arcadia = m_launched_by_arcadia;
  context.multiple_discs = m_system.GetDVDInterface().HasOtherDiscs();
  context.selected_slot = static_cast<int>(State::GetSelectedSlot());
  for (u32 slot = 1; slot <= State::NUM_STATES; ++slot)
    context.slot_dates.push_back(File::Exists(State::GetSlotFilename(slot)) ?
                                     State::GetInfoStringOfSlot(slot) :
                                     std::string());
  return context;
}
