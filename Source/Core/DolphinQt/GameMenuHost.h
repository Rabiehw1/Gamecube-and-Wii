// Copyright 2026 Gekko and Broadway contributors
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified by Gekko and Broadway contributors on 2026-12-18 for the themed in-game menus.

// Runs the Arcadia game menu (VideoCommon/GameMenu.h) for the Qt app: opens it
// with the Guide button or Escape, pauses the game while it is open, keeps the
// paused picture redrawn so the menu can be seen and used, and carries out what
// the menu asks for. Lives on the UI thread.

#pragma once

#include <QObject>
#include <atomic>
#include <memory>

class QTimer;

namespace Core
{
class System;
}

namespace VideoCommon
{
struct GameMenuContext;
struct GameMenuRequest;
}  // namespace VideoCommon

class GameMenuHost : public QObject
{
  Q_OBJECT

public:
  GameMenuHost(Core::System& system, bool launched_by_arcadia, QObject* parent = nullptr);

  // The Guide button: opens the menu, or closes it and resumes the game.
  void ToggleFromGuide();
  // Escape: opens the menu. While it is open, the menu itself handles Escape.
  void OpenFromKeyboard();

  // Reads every connected gamepad, passes the held buttons to the menu and
  // returns whether Guide was pressed since the last call. Hotkey thread only.
  static bool PollPad();

signals:
  void ResetRequested();
  void ScreenshotRequested();
  void ReturnToLibraryRequested();
  void NativePaneRequested(int pane);
  void HotkeysRequested();
  void MemoryCardsRequested();
  void PickDiscRequested();

private:
  void Open();
  void Close(bool resume);
  void Tick();
  void Handle(const VideoCommon::GameMenuRequest& request);
  void Repaint();
  VideoCommon::GameMenuContext Context() const;

  Core::System& m_system;
  const bool m_launched_by_arcadia;
  QTimer* m_timer;
  // Closed with "resume": waiting for the buttons that closed it to be let go,
  // so the game doesn't receive them.
  bool m_resume_pending = false;
  bool m_pause_owned = false;
  bool m_native = false;
  std::shared_ptr<std::atomic<int>> m_save_result;
};
