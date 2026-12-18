# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
dolphin_fetchcontent_declare(
  mgba
  GIT_REPOSITORY https://github.com/mgba-emu/mgba.git
# Note: GIT_SHALLOW would fail because this isn't a tag.
GIT_TAG 0b40863f64d0940f333fa1c638e75f86f8a26a33
)

set(LIBMGBA_ONLY ON)
set(USE_LZMA ON)

FetchContent_MakeAvailable(mgba)

# Use `crc32` function from zlib rather than a handrolled one.
target_compile_definitions(mgba PRIVATE HAVE_CRC32)
target_link_libraries(mgba ZLIB::ZLIB)

# We use these API features to load BIOS, ROM and save files.
target_compile_definitions(mgba INTERFACE ENABLE_VFS ENABLE_DIRECTORIES)

add_library(mGBA::mgba ALIAS mgba)
