# Modified 2026-12-18 for Windows-only Gekko and Broadway builds.
include_directories(${PROJECT_SOURCE_DIR}/include ${PROJECT_SOURCE_DIR}/thirdparty/include)

option(ENABLE_IO_THREAD "Start up a separate I/O thread, otherwise I'd need to call an update function" ON)
option(USE_STATIC_CRT "Use /MT[d] for dynamic library" OFF)
option(WARNINGS_AS_ERRORS "When enabled, compiles with `-Werror` (on *nix platforms)." OFF)

if (NOT MSVC)
  set(CMAKE_CXX_STANDARD 14)
endif()

set(BASE_RPC_SRC
    ${PROJECT_SOURCE_DIR}/include/discord_rpc.h
    discord_rpc.cpp
    ${PROJECT_SOURCE_DIR}/include/discord_register.h
    rpc_connection.h
    rpc_connection.cpp
    serialization.h
    serialization.cpp
    connection.h
    backoff.h
    msg_queue.h
)

if (${BUILD_SHARED_LIBS})
  set(BASE_RPC_SRC ${BASE_RPC_SRC} dllmain.cpp)
endif(${BUILD_SHARED_LIBS})

add_definitions(-DDISCORD_WINDOWS)
set(BASE_RPC_SRC ${BASE_RPC_SRC} connection_win.cpp discord_register_win.cpp)
add_library(discord-rpc ${BASE_RPC_SRC})
if (MSVC)
  if(USE_STATIC_CRT)
    foreach(CompilerFlag
            CMAKE_CXX_FLAGS
            CMAKE_CXX_FLAGS_DEBUG
            CMAKE_CXX_FLAGS_RELEASE
            CMAKE_C_FLAGS
            CMAKE_C_FLAGS_DEBUG
            CMAKE_C_FLAGS_RELEASE)
      string(REPLACE "/MD" "/MT" ${CompilerFlag} "${${CompilerFlag}}")
    endforeach()
  endif(USE_STATIC_CRT)
  target_compile_options(discord-rpc PRIVATE /EHsc
      /Wall
      /wd4100 # unreferenced formal parameter
      /wd4514 # unreferenced inline
      /wd4625 # copy constructor deleted
      /wd5026 # move constructor deleted
      /wd4626 # move assignment operator deleted
      /wd4668 # not defined preprocessor macro
      /wd4710 # function not inlined
      /wd4711 # function was inlined
      /wd4820 # structure padding
      /wd4946 # reinterpret_cast used between related classes
      /wd5027 # move assignment operator was implicitly defined as deleted
  )
endif(MSVC)
target_link_libraries(discord-rpc PRIVATE psapi advapi32)

target_include_directories(discord-rpc PRIVATE ${RAPIDJSON}/include)

if (NOT ${ENABLE_IO_THREAD})
  target_compile_definitions(discord-rpc PUBLIC -DDISCORD_DISABLE_IO_THREAD)
endif (NOT ${ENABLE_IO_THREAD})

if (${BUILD_SHARED_LIBS})
  target_compile_definitions(discord-rpc PUBLIC -DDISCORD_DYNAMIC_LIB)
  target_compile_definitions(discord-rpc PRIVATE -DDISCORD_BUILDING_SDK)
endif(${BUILD_SHARED_LIBS})

# install

install(
    TARGETS discord-rpc
    EXPORT "discord-rpc"
    RUNTIME
        DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY
        DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE
        DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
)

install(
    FILES
        "../include/discord_rpc.h"
		"../include/discord_register.h"
    DESTINATION "include"
)
