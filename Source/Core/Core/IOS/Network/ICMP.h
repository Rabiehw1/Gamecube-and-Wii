// Copyright 2012 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#pragma once

#include <winsock2.h>

#include "Common/CommonTypes.h"

int icmp_echo_req(const u32 s, const sockaddr_in* addr, const u8* data, const u32 data_length);
int icmp_echo_rep(const u32 s, sockaddr_in* addr, const u32 timeout, const u32 data_length);
