# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
project(hidapi)

add_library(hidapi STATIC hidapi-src/hidapi/hidapi.h)
target_include_directories(hidapi PUBLIC hidapi-src/hidapi)

target_sources(hidapi PRIVATE hidapi-src/windows/hid.c)

add_library(Hidapi::Hidapi ALIAS hidapi)
