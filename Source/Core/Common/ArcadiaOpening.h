// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>

namespace ArcadiaOpening
{
// The Qt host owns the gate. The video thread reports the first new present.
inline std::atomic<bool> active{false};
inline std::atomic<bool> ready{false};
}
