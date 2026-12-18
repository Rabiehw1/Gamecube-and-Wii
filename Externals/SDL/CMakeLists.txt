# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
set(SDL_TESTS OFF)
set(SDL_DISABLE_INSTALL ON)
set(SDL_DISABLE_INSTALL_DOCS ON)
set(SDL_INSTALL_TESTS OFF)

# The Windows Qt host plays the Arcadia sequence on a separate SDL stream.
set(SDL_AUDIO ON)
set(SDL_VIDEO OFF)
set(SDL_GPU OFF)
set(SDL_RENDER OFF)
set(SDL_CAMERA OFF)
set(SDL_DIALOG OFF)
set(SDL_TRAY OFF)

if(CCACHE_BIN)
  set(SDL_CCACHE ON)
  set(CCACHE_BINARY ${CCACHE_BIN})
endif()

if(LibUSB_TYPE STREQUAL Bundled)
  set(LibUSB_FOUND TRUE)
  set(SDL_HIDAPI_LIBUSB_SHARED OFF)
endif()

add_subdirectory(SDL)
