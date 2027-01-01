cmake_minimum_required(VERSION 3.24)
project(ebf VERSION 1.0.0 LANGUAGES C CXX)

if(WIN32)
  enable_language(RC)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN YES)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "Build type" FORCE)
endif()

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

option(EBF_BUILD_TESTS "Enable test building" OFF)
option(EBF_BUILD_EXAMPLES "Enable example building" ON)
option(EBF_ADD_LOG_CONSOLE_CHANNEL "Enable auto adding of console log" OFF)
option(EBF_CALL_WATCHDOG_DIRECTLY "Enable call of watchdog directly" ON)
option(EBF_ENABLE_COVERAGE "Enable coverage reporting" OFF)
option(EBF_COVERAGE_MIN_LINE
       "Minimum required line coverage percentage (0 to disable)" 0)
option(EBF_COVERAGE_MIN_BRANCH
       "Minimum required branch coverage percentage (0 to disable)" 0)
option(EBF_ENABLE_ODR_CHECK
       "Enable LTO and -Wodr to catch ODR/ABI mismatches (Linux/Unix only)" OFF)

if(EBF_ENABLE_ODR_CHECK)
  if(EBF_ENABLE_COVERAGE)
    message(
      FATAL_ERROR
        "EBF_ENABLE_ODR_CHECK and EBF_ENABLE_COVERAGE cannot be enabled together"
    )
  endif()

  if(UNIX AND CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    add_compile_options(-flto=auto -Wodr -Werror=odr)
    add_link_options(-flto=auto -Wodr -Werror=odr)
  elseif(UNIX AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(-flto=thin -Werror=odr)
    add_link_options(-flto=thin -Werror=odr)
  else()
    message(
      WARNING
        "EBF_ENABLE_ODR_CHECK is supported only on Linux/Unix with GCC or Clang"
    )
  endif()
endif()

# Resolve canonical paths so coverage works even when Qt Creator uses junction
# links
file(REAL_PATH "${CMAKE_CURRENT_SOURCE_DIR}" _EBF_REAL_SOURCE_DIR)
file(REAL_PATH "${CMAKE_BINARY_DIR}" _EBF_REAL_BINARY_DIR)

add_library(ebf_coverage_compile INTERFACE)
add_library(ebf_coverage_link INTERFACE)
if(EBF_ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(
    ebf_coverage_compile
    INTERFACE
      --coverage -O0 -g -fprofile-update=atomic
      "-fprofile-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}=${_EBF_REAL_SOURCE_DIR}"
  )
  target_link_options(ebf_coverage_link INTERFACE --coverage)
endif()

set(EBF_LOG_LEVEL "NONE"
    CACHE
      STRING
      "EBF Logging level (NONE, TRACE, DEBUG, INFO, WARNING, ERROR, PANIC)")
set(ALLOWED_LOG_LEVELS "NONE" "TRACE" "DEBUG" "INFO" "WARNING" "ERROR" "PANIC")
# GUI prompt (ccmake, cmake-gui, IDE)
set_property(CACHE EBF_LOG_LEVEL PROPERTY STRINGS ${ALLOWED_LOG_LEVELS})

# Strip & empty validate
string(STRIP "${EBF_LOG_LEVEL}" _EBF_LOG_LEVEL_CLEAN)
if(_EBF_LOG_LEVEL_CLEAN STREQUAL "")
  message(
    FATAL_ERROR
      "EBF_LOG_LEVEL cannot be empty. Allowed values: ${ALLOWED_LOG_LEVELS}")
endif()

string(TOUPPER "${_EBF_LOG_LEVEL_CLEAN}" _EBF_LOG_LEVEL_UPPER)
# Validate _EBF_LOG_LEVEL_UPPER
if(NOT _EBF_LOG_LEVEL_UPPER IN_LIST ALLOWED_LOG_LEVELS)
  message(
    FATAL_ERROR
      "Invalid value EBF_LOG_LEVEL='${EBF_LOG_LEVEL}'. "
      "Allowed ones: ${ALLOWED_LOG_LEVELS}")
endif()

set(EBF_LOG_LEVEL "${_EBF_LOG_LEVEL_UPPER}")
unset(_EBF_LOG_LEVEL_CLEAN)
unset(_EBF_LOG_LEVEL_UPPER)

# EBF_LOG_LEVEL string to int
list(FIND ALLOWED_LOG_LEVELS "${EBF_LOG_LEVEL}" EBF_LOG_LEVEL_INT)
# EBF_LOG_LEVEL_NUM string to enum
set(LOG_LEVEL_ENUM_NAMES
    "EEBFLogSeverityMax"
    "EEBFLogSeverityTrace"
    "EEBFLogSeverityDebug"
    "EEBFLogSeverityInfo"
    "EEBFLogSeverityWarning"
    "EEBFLogSeverityError"
    "EEBFLogSeverityPanic")
list(GET LOG_LEVEL_ENUM_NAMES ${EBF_LOG_LEVEL_INT} EBF_LOG_LEVEL_ENUM)

message(STATUS "EBF build tests: ${EBF_BUILD_TESTS}")
message(STATUS "EBF build examples: ${EBF_BUILD_EXAMPLES}")
message(STATUS "EBF logging level: ${EBF_LOG_LEVEL_ENUM}")
message(STATUS "EBF add log console channel: ${EBF_ADD_LOG_CONSOLE_CHANNEL}")
message(STATUS "EBF call watchdog directly: ${EBF_CALL_WATCHDOG_DIRECTLY}")
message(STATUS "EBF enable test coverage: ${EBF_ENABLE_COVERAGE}")
message(STATUS "EBF enable ODR check: ${EBF_ENABLE_ODR_CHECK}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(EBF_PUBLIC_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/inc
    "${CMAKE_CURRENT_BINARY_DIR}")
set(EBF_PRIVATE_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR}/src)
set(EBF_INCLUDES ${EBF_PUBLIC_INCLUDES} ${EBF_PRIVATE_INCLUDES})
set(EBF_PUBLIC_LIBRARIES Threads::Threads ebf_coverage_link)
set(EBF_PRIVATE_LIBRARIES ebf_coverage_compile)
set(EBF_LIBRARIES ${EBF_PUBLIC_LIBRARIES} ${EBF_PRIVATE_LIBRARIES})
file(GLOB EBF_INCLUDE_FILES CONFIGURE_DEPENDS "inc/*.h*" "src/*.h*"
     "inc/sm/*.h*")
set(EBF_SOURCE_FILES
    src/CEBFAsyncTaskProcessor.cpp
    src/CEBFAsyncTaskThread.cpp
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannel.cpp
    src/CEBFPlatformDependent.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceProcessor.cpp
    src/CEBFShutdown.cpp
    src/CEBFShutdownThreadRegistrator.cpp
    src/CEBFTimer.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    README.md)

message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

include(GenerateExportHeader)
add_library(${PROJECT_NAME} SHARED ${EBF_INCLUDE_FILES} ${EBF_SOURCE_FILES})
set_target_properties(
  ${PROJECT_NAME}
  PROPERTIES VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})

# Keep the Windows file version in sync with the CMake project version.
if(WIN32)
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EBFVersion.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/EBFVersion.rc"
    @ONLY)
  target_sources(
    ${PROJECT_NAME}
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/EBFVersion.rc")
endif()

generate_export_header(
  ${PROJECT_NAME}
  EXPORT_MACRO_NAME EBF_EXPORT
  STATIC_DEFINE EBF_STATIC_DEFINE)
target_compile_definitions(
  ${PROJECT_NAME}
  PUBLIC
    EBF_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    EBF_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    EBF_VERSION_PATCH=${PROJECT_VERSION_PATCH}
    EBF_VERSION_STRING="${PROJECT_VERSION}")
target_include_directories(
  ${PROJECT_NAME}
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/inc>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
  PRIVATE ${EBF_PRIVATE_INCLUDES})
if(EBF_LOG_LEVEL_ENUM)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE EBF_LOG_LEVEL_ENUM=${EBF_LOG_LEVEL_ENUM})
endif()
if(EBF_CALL_WATCHDOG_DIRECTLY)
  target_compile_definitions(${PROJECT_NAME} PUBLIC EBF_CALL_WATCHDOG_DIRECTLY)
endif()
if(EBF_ADD_LOG_CONSOLE_CHANNEL)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE EBF_ADD_LOG_CONSOLE_CHANNEL)
endif()

if(MSVC)
  target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
  target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(
  ${PROJECT_NAME}
  PUBLIC ${EBF_PUBLIC_LIBRARIES}
  PRIVATE ${EBF_PRIVATE_LIBRARIES})

# Install the shared library, public headers and generated export header.
# Export the public interface targets so downstream projects can link to EBF.
install(
  TARGETS ${PROJECT_NAME} ebf_coverage_link
  EXPORT ebfTargets
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

install(
  DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/inc/"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
  FILES_MATCHING
  PATTERN "*.h"
  PATTERN "*.hpp")

install(
  FILES "${CMAKE_CURRENT_BINARY_DIR}/ebf_export.h"
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

install(
  EXPORT ebfTargets
  FILE ebfTargets.cmake
  NAMESPACE ebf::
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ebf")

configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ebfConfig.cmake.in"
  "${CMAKE_CURRENT_BINARY_DIR}/ebfConfig.cmake"
  INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ebf")

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/ebfConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion)

install(
  FILES "${CMAKE_CURRENT_BINARY_DIR}/ebfConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/ebfConfigVersion.cmake"
  DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/ebf")

if(EBF_BUILD_EXAMPLES)
  add_subdirectory(example)
endif()

if(EBF_BUILD_TESTS)

  enable_testing()
  include(FetchContent)

  # MSVC only: force GTest to use dynamic CRT (/MD)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  # Disable GTest installation for cmake --install
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)

  fetchcontent_declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest
    GIT_TAG v1.15.2
    FIND_PACKAGE_ARGS NAMES GTest)
  fetchcontent_makeavailable(googletest)

  set(TEST_APP_NAMES
      logger-ut framework-ut eventprocessor-ut timer-ut asynctask-ut watchdog-ut
      shutdown-ut
  )

  # Unit tests intentionally link a static copy of the implementation.
  # Several tests exercise private implementation classes from src/. Linking
  # those tests against the shared library would require exporting internal
  # symbols and would accidentally turn implementation details into ABI.
  add_library(ebf_test_support STATIC ${EBF_SOURCE_FILES})
  # The test support library is a static copy, so public declarations must
  # not be marked dllimport when compiling it or its dependent test targets.
  target_compile_definitions(
    ebf_test_support
    PUBLIC
      EBF_STATIC_DEFINE EBF_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
      EBF_VERSION_MINOR=${PROJECT_VERSION_MINOR}
      EBF_VERSION_PATCH=${PROJECT_VERSION_PATCH}
      EBF_VERSION_STRING="${PROJECT_VERSION}")
  target_include_directories(
    ebf_test_support
    PUBLIC ${EBF_PUBLIC_INCLUDES}
    PRIVATE ${EBF_PRIVATE_INCLUDES})
  target_link_libraries(
    ebf_test_support
    PUBLIC Threads::Threads ebf_coverage_link
    PRIVATE ${EBF_PRIVATE_LIBRARIES})
  if(EBF_LOG_LEVEL_ENUM)
    target_compile_definitions(
      ebf_test_support
      PRIVATE EBF_LOG_LEVEL_ENUM=${EBF_LOG_LEVEL_ENUM})
  endif()
  if(EBF_CALL_WATCHDOG_DIRECTLY)
    target_compile_definitions(
      ebf_test_support
      PUBLIC EBF_CALL_WATCHDOG_DIRECTLY)
  endif()
  if(EBF_ADD_LOG_CONSOLE_CHANNEL)
    target_compile_definitions(
      ebf_test_support
      PRIVATE EBF_ADD_LOG_CONSOLE_CHANNEL)
  endif()
  if(MSVC)
    target_compile_options(ebf_test_support PRIVATE /W4)
  else()
    target_compile_options(ebf_test_support PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  set(TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR} ${EBF_PRIVATE_INCLUDES})
  set(TEST_LIBRARIES ebf_test_support GTest::gmock_main)
  if(WIN32)
    list(APPEND TEST_LIBRARIES winmm)
  endif()

  message(STATUS "Test includes: ${TEST_INCLUDES}")
  message(STATUS "Test libraries: ${TEST_LIBRARIES}")

  foreach(name IN LISTS TEST_APP_NAMES)
    add_executable(${name} test/${name}.cpp)
    target_include_directories(${name} PRIVATE ${TEST_INCLUDES})
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_compile_definitions(${name} PRIVATE TEST_PROJECT_NAME="${name}")
    target_link_libraries(${name} PRIVATE ${TEST_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
  endforeach()

endif()

if(EBF_ENABLE_COVERAGE)
  if(NOT EBF_BUILD_TESTS)
    message(
      WARNING
        "EBF_ENABLE_COVERAGE is ON, but EBF_BUILD_TESTS is OFF. "
        "No tests will run for coverage.")
  endif()

  find_package(Python3 COMPONENTS Interpreter QUIET)
  set(_GCOVR_HINTS "")
  if(Python3_EXECUTABLE)
    get_filename_component(_PYTHON_DIR "${Python3_EXECUTABLE}" DIRECTORY)
    list(APPEND _GCOVR_HINTS "${_PYTHON_DIR}" "${_PYTHON_DIR}/Scripts")
  endif()
  if(WIN32)
    file(GLOB _USER_PYTHON_SCRIPTS
         "$ENV{USERPROFILE}/AppData/Local/Python/*/Scripts")
    list(APPEND _GCOVR_HINTS ${_USER_PYTHON_SCRIPTS})
  endif()

  find_program(GCOVR_EXECUTABLE gcovr HINTS ${_GCOVR_HINTS})
  message(STATUS "Gcovr executable: ${GCOVR_EXECUTABLE}")

  if(GCOVR_EXECUTABLE)
    get_filename_component(_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_program(GCOV_EXECUTABLE gcov HINTS "${_COMPILER_DIR}")

    set(_GCOV_EXEC_ARGS "")
    if(GCOV_EXECUTABLE)
      list(APPEND _GCOV_EXEC_ARGS --gcov-executable "${GCOV_EXECUTABLE}")
    endif()

    set(COVERAGE_REPORT_DIR "${_EBF_REAL_BINARY_DIR}/coverage-report")

    set(_GCOVR_THRESHOLD_ARGS "")
    if(EBF_COVERAGE_MIN_LINE GREATER 0)
      list(APPEND _GCOVR_THRESHOLD_ARGS --fail-under-line
           "${EBF_COVERAGE_MIN_LINE}")
    endif()
    if(EBF_COVERAGE_MIN_BRANCH GREATER 0)
      list(APPEND _GCOVR_THRESHOLD_ARGS --fail-under-branch
           "${EBF_COVERAGE_MIN_BRANCH}")
    endif()

    add_custom_target(
      coverage
      # 1. Clean old execution counters (.gcda) before running tests
      COMMAND ${CMAKE_COMMAND} -E make_directory "${COVERAGE_REPORT_DIR}"
      COMMAND
        ${GCOVR_EXECUTABLE}
        -r
        "${_EBF_REAL_SOURCE_DIR}"
        --object-directory
        "${_EBF_REAL_BINARY_DIR}"
        --delete
        # 2. Run all unit tests via CTest
      COMMAND
        ${CMAKE_CTEST_COMMAND} --output-on-failure
        # 3. Generate terminal summary (with branches), HTML report, and enforce
        # CI thresholds
      COMMAND
        ${GCOVR_EXECUTABLE}
        -r
        "${_EBF_REAL_SOURCE_DIR}"
        --object-directory
        "${_EBF_REAL_BINARY_DIR}"
        ${_GCOV_EXEC_ARGS}
        -j
        1
        --filter
        ".*[\\/](inc|src)[\\/].*"
        --exclude
        ".*[\\/]_deps[\\/].*"
        --txt-metric
        branch
        --exclude-throw-branches
        --exclude-unreachable-branches
        --print-summary
        --html-details
        "${COVERAGE_REPORT_DIR}/index.html"
        ${_GCOVR_THRESHOLD_ARGS}
      DEPENDS ${TEST_APP_NAMES}
      WORKING_DIRECTORY "${_EBF_REAL_BINARY_DIR}"
      SOURCES "${_EBF_REAL_SOURCE_DIR}/CMakeLists.txt"
      COMMENT
        "Running unit tests and generating code and branch coverage report..."
      VERBATIM)
  else()
    message(
      WARNING
        "gcovr not found. Install it (pip install gcovr) "
        "to enable the 'coverage' target.")
  endif()
endif()
