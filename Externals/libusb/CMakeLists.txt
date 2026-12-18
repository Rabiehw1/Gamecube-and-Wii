# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
add_library(usb STATIC EXCLUDE_FROM_ALL
  libusb/libusb/core.c
  libusb/libusb/descriptor.c
  libusb/libusb/hotplug.c
  libusb/libusb/io.c
  libusb/libusb/strerror.c
  libusb/libusb/sync.c
)

set_target_properties(usb PROPERTIES VERSION 1.0.26)
target_include_directories(usb BEFORE PUBLIC libusb/libusb PRIVATE libusb/msvc)

target_sources(usb PRIVATE
  libusb/libusb/os/threads_windows.c
  libusb/libusb/os/windows_common.c
  libusb/libusb/os/windows_usbdk.c
  libusb/libusb/os/windows_winusb.c
  libusb/libusb/os/events_windows.c
)
set(PLATFORM_WINDOWS TRUE)

# We don't create an ALIAS here so that dependencies (SDL) that try_compile libusb
# don't fail due to LibUSB::LibUSB being an alias target
add_library(LibUSB::LibUSB INTERFACE IMPORTED GLOBAL)
target_link_libraries(LibUSB::LibUSB
  INTERFACE
    usb
)
target_include_directories(LibUSB::LibUSB
  INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/libusb/libusb
)
