# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
add_library(uicommon
  AutoUpdate.cpp
  AutoUpdate.h
  CommandLineParse.cpp
  CommandLineParse.h
  DiscordPresence.cpp
  DiscordPresence.h
  GameFile.cpp
  GameFile.h
  GameFileCache.cpp
  GameFileCache.h
  NetPlayIndex.cpp
  NetPlayIndex.h
  ResourcePack/Manager.cpp
  ResourcePack/Manager.h
  ResourcePack/Manifest.cpp
  ResourcePack/Manifest.h
  ResourcePack/ResourcePack.cpp
  ResourcePack/ResourcePack.h
  UICommon.cpp
  UICommon.h
)

target_link_libraries(uicommon
PUBLIC
  common
  core
  cpp-optparse
  MINIZIP::minizip-ng
  pugixml

PRIVATE
  fmt::fmt
)

if(_M_X86_64)
  target_link_libraries(uicommon PRIVATE bdisasm)
endif()

if(TARGET LibUSB::LibUSB)
  target_link_libraries(uicommon PRIVATE LibUSB::LibUSB)
endif()

if(USE_DISCORD_PRESENCE)
  target_compile_definitions(uicommon PRIVATE USE_DISCORD_PRESENCE GEKKO_DISCORD_CLIENT_ID="${GEKKO_DISCORD_CLIENT_ID}")
  target_link_libraries(uicommon PRIVATE discord-rpc)
endif()

if(MSVC)
  # Add precompiled header
  target_link_libraries(uicommon PRIVATE use_pch)
endif()
