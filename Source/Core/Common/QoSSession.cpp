// Copyright 2017 Dolphin Emulator Project
// SPDX-License-Identifier: GPL-2.0-or-later
// Modified 2026-12-18 for Windows-only Gekko and Broadway builds.

#include "Common/QoSSession.h"

#include <Qos2.h>
#pragma comment(lib, "qwave")

namespace Common
{
QoSSession::QoSSession(ENetPeer* peer, int tos_val) : m_peer(peer)
{
  QOS_VERSION ver = {1, 0};

  if (!QOSCreateHandle(&ver, &m_qos_handle))
    return;

  sockaddr_in sin = {};

  sin.sin_family = AF_INET;
  sin.sin_port = ENET_HOST_TO_NET_16(peer->host->address.port);
  sin.sin_addr.s_addr = peer->host->address.host;

  if (QOSAddSocketToFlow(m_qos_handle, peer->host->socket, reinterpret_cast<PSOCKADDR>(&sin),
                         QOSTrafficTypeControl, QOS_NON_ADAPTIVE_FLOW, &m_qos_flow_id))
  {
    // We shift the complete ToS value by 3 to get rid of the 3 bit ECN field
    DWORD dscp = static_cast<DWORD>(tos_val >> 3);

    // Sets DSCP to the same as Linux
    // This will fail if we're not admin, but we ignore it
    QOSSetFlow(m_qos_handle, m_qos_flow_id, QOSSetOutgoingDSCPValue, sizeof(DWORD), &dscp, 0,
               nullptr);

    m_success = true;
  }
}

QoSSession::~QoSSession()
{
  if (m_qos_handle == nullptr)
    return;

  if (m_qos_flow_id != 0)
    QOSRemoveSocketFromFlow(m_qos_handle, m_peer->host->socket, m_qos_flow_id, 0);

  QOSCloseHandle(m_qos_handle);
}

QoSSession& QoSSession::operator=(QoSSession&& session)
{
  if (this != &session)
  {
    m_qos_handle = session.m_qos_handle;
    m_qos_flow_id = session.m_qos_flow_id;
    m_peer = session.m_peer;

    session.m_qos_handle = nullptr;
    session.m_qos_flow_id = 0;
    session.m_peer = nullptr;
    m_success = session.m_success;
    session.m_success = false;
  }

  return *this;
}
}  // namespace Common
