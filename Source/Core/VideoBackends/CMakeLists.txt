# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
add_subdirectory(OGL)
add_subdirectory(Null)
add_subdirectory(Software)

add_subdirectory(D3DCommon)
add_subdirectory(D3D)
add_subdirectory(D3D12)

if(ENABLE_VULKAN)
  add_subdirectory(Vulkan)
endif()
