// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "DolphinQt/GameMenuHost.h"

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
// Longest wait for the closing button to be let go before the game resumes.
constexpr qint64 RELEASE_WAIT_MS = 1000;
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
  if (g_game_menu.IsOpen())
    Close(true);
  else
    Open();
}

void GameMenuHost::OpenFromKeyboard()
{
  if (!g_game_menu.IsOpen())
    Open();
}

void GameMenuHost::Open()
{
  const Core::State state = Core::GetState(m_system);
  if (state != Core::State::Running && state != Core::State::Paused)
    return;

  if (state == Core::State::Running)
    Core::SetState(m_system, Core::State::Paused);
  m_resume_pending = false;
  g_game_menu.Open(Context());
  m_timer->start();
}

void GameMenuHost::Close(bool resume)
{
  g_game_menu.Close();
  if (resume)
  {
    m_resume_pending = true;
    m_resume_wait.start();
  }
  // Keeps redrawing until the menu is off the screen and the game has resumed.
  m_timer->start();
}

void GameMenuHost::Tick()
{
  for (const VideoCommon::GameMenuRequest& request : g_game_menu.TakeRequests())
    Handle(request);

  if (g_game_menu.IsOpen())
  {
    Repaint();
    return;
  }

  if (m_resume_pending)
  {
    if (g_game_menu.GetPad().AnyHeld() && m_resume_wait.elapsed() < RELEASE_WAIT_MS)
    {
      Repaint();
      return;
    }
    m_resume_pending = false;
    if (Core::GetState(m_system) == Core::State::Paused)
      Core::SetState(m_system, Core::State::Running);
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
    State::Save(m_system, static_cast<u32>(request.slot));
    Close(true);
    break;
  case GameMenuAction::LoadState:
    State::Load(m_system, static_cast<u32>(request.slot));
    Close(true);
    break;
  case GameMenuAction::DeleteState:
    File::Delete(State::GetSlotFilename(static_cast<u32>(request.slot)));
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
  case GameMenuAction::ConfigureButtons:
    Close(false);
    emit ConfigureButtonsRequested();
    break;
  case GameMenuAction::MoreSettings:
    Close(false);
    emit MoreSettingsRequested();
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
    context.slot_dates.push_back(
        State::GetUnixTimeOfSlot(slot) != 0 ? State::GetInfoStringOfSlot(slot) : std::string());
  return context;
}
