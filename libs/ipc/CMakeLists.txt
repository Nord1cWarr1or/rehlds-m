#-------------------------------------------------------------------------------
# Project Definition
#-------------------------------------------------------------------------------

project("Ipc")

#-------------------------------------------------------------------------------
# Target Definition
#-------------------------------------------------------------------------------

set(TARGET_NAME "ipc")
set(TARGET_ALIAS "Ipc::${TARGET_NAME}")

add_library("${TARGET_NAME}")
add_library("${TARGET_ALIAS}" ALIAS "${TARGET_NAME}")

#-------------------------------------------------------------------------------
# Source Files
#-------------------------------------------------------------------------------

set(HPP_SOURCES_DIR "${PROJECT_SOURCE_DIR}/include/${TARGET_NAME}")
set(CPP_SOURCES_DIR "${PROJECT_SOURCE_DIR}/src/${TARGET_NAME}")

target_sources("${TARGET_NAME}"
  PUBLIC
    "${HPP_SOURCES_DIR}/command_tracker.hpp"
    "${HPP_SOURCES_DIR}/console_history.hpp"
    "${HPP_SOURCES_DIR}/history_sink.hpp"
    "${HPP_SOURCES_DIR}/ipc_server.hpp"
    "${HPP_SOURCES_DIR}/protocol.hpp"
    "${HPP_SOURCES_DIR}/runtime.hpp"

  PRIVATE
    "${CPP_SOURCES_DIR}/command_tracker.cpp"
    "${CPP_SOURCES_DIR}/console_history.cpp"
    "${CPP_SOURCES_DIR}/protocol.cpp"
    "${CPP_SOURCES_DIR}/runtime.cpp"
)

if(WIN32)
  target_sources("${TARGET_NAME}"
    PRIVATE
      "${CPP_SOURCES_DIR}/windows/ipc_server.cpp"
  )
else()
  target_sources("${TARGET_NAME}"
    PRIVATE
      "${CPP_SOURCES_DIR}/linux/ipc_server.cpp"
  )
endif()

#-------------------------------------------------------------------------------
# Include Directories
#-------------------------------------------------------------------------------

target_include_directories("${TARGET_NAME}"
  PUBLIC
    "${PROJECT_SOURCE_DIR}/include"
)

#-------------------------------------------------------------------------------
# Link Libraries
#-------------------------------------------------------------------------------

target_link_libraries("${TARGET_NAME}"
  PUBLIC
    "${LIB_THREADS}"
    "${LIB_UTIL}"
    "${LIB_MODEL}"
    "${LIB_JSON}"

  PRIVATE
    "${LIB_SPDLOG}"

    $<$<OR:$<PLATFORM_ID:Linux>,$<PLATFORM_ID:Darwin>>:
      "${LIB_C}"
      "${LIB_MATH}"
    >
)

#-------------------------------------------------------------------------------
# Unit Tests
#-------------------------------------------------------------------------------

if(BUILD_UNIT_TESTS)
  add_subdirectory("tests")
endif()
