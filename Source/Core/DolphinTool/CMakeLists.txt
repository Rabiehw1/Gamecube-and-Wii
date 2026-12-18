# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
add_executable(dolphin-tool
  ToolHeadlessPlatform.cpp
  ExtractCommand.cpp
  ExtractCommand.h
  ConvertCommand.cpp
  ConvertCommand.h
  VerifyCommand.cpp
  VerifyCommand.h
  HeaderCommand.cpp
  HeaderCommand.h
  ToolMain.cpp
)

target_sources(dolphin-tool PRIVATE DolphinTool.exe.manifest DolphinTool.rc)

set_target_properties(dolphin-tool PROPERTIES
  DEBUG_POSTFIX    D
  OUTPUT_NAME      DolphinTool
)

target_link_libraries(dolphin-tool
PRIVATE
  discio
  uicommon
  cpp-optparse
  fmt::fmt
)

if(MSVC)
  # Add precompiled header
  target_link_libraries(dolphin-tool PRIVATE use_pch)
endif()

set(CPACK_PACKAGE_EXECUTABLES ${CPACK_PACKAGE_EXECUTABLES} dolphin-tool)
