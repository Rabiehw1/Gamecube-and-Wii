// Copyright 2017 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Common/WorkQueueThread.h"

struct cubeb;

namespace CubebUtils
{
std::shared_ptr<cubeb> GetContext();
std::vector<std::pair<std::string, std::string>> ListInputDevices();
const void* GetInputDeviceById(std::string_view id);
std::vector<std::pair<std::string, std::string>> ListOutputDevices();
const void* GetOutputDeviceById(std::string_view id);

std::vector<std::string_view> GetBackendNames();
std::string_view GetCubebBackendDisplayName(std::string_view backend_name);

// Helper used to handle Windows COM library for cubeb WASAPI backend
class CoInitSyncWorker
{
public:
  using FunctionType = std::function<void()>;

  CoInitSyncWorker(std::string worker_name);
  ~CoInitSyncWorker();

  bool Execute(FunctionType f);

private:
  Common::AsyncWorkThread m_work_queue;
  bool m_coinit_success = false;
  bool m_should_couninit = false;
};
}  // namespace CubebUtils
