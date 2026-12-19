// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <mutex>
#include <vector>

namespace ArcadiaOpening
{
// The Qt host owns the gate. The video thread reports the first new present.
inline std::atomic<bool> active{false};
inline std::atomic<bool> ready{false};
inline constexpr int width = 1280, height = 720;
// Only the newest decoded frame is needed. The producer and renderer exchange
// buffers under this lock, without holding it during GPU uploads or decoding.
inline std::mutex frame_mutex;
inline std::vector<unsigned char> pending;
inline bool available = false;
}
