# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
add_executable(dsptool DSPTool.cpp StubHost.cpp)
target_link_libraries(dsptool core)
