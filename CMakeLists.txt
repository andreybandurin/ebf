cmake_minimum_required(VERSION 3.10)
project(ebf LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE "DEBUG")

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

option(EBF_BUILD_TESTS "Enable test building" OFF)
option(EBF_ADD_LOG_CONSOLE_CHANNEL "Enable auto adding of console log" OFF)
option(EBF_CALL_WATCHDOG_DIRECTLY "Enable call of watchdog directly" ON)
option(EBF_ENABLE_COVERAGE "Enable coverage reporting" OFF)

add_library(ebf_coverage_compile INTERFACE)
add_library(ebf_coverage_link INTERFACE)
if(EBF_ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(
    ebf_coverage_compile
    INTERFACE --coverage -O0 -g -fprofile-update=atomic)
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

message(STATUS "EBF logging level: ${EBF_LOG_LEVEL_ENUM}")
message(STATUS "EBF add log console channel: ${EBF_ADD_LOG_CONSOLE_CHANNEL}")
message(STATUS "EBF call watchdog directly: ${EBF_CALL_WATCHDOG_DIRECTLY}")
message(STATUS "EBF build tests: ${EBF_BUILD_TESTS}")
message(STATUS "EBF enable test coverage: ${EBF_ENABLE_COVERAGE}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(EBF_INCLUDES ${CMAKE_SOURCE_DIR}/inc ${CMAKE_SOURCE_DIR}/src)
set(EBF_LIBRARIES Threads::Threads stdc++ ebf_coverage_compile ebf_coverage_link
)
file(GLOB EBF_INCLUDE_FILES "inc/*.h*" "src/*.h*" "inc/sm/*.h*")
set(EBF_SOURCE_FILES
    src/CEBFAsyncTaskProcessor.cpp
    src/CEBFAsyncTaskThread.cpp
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannel.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceProcessor.cpp
    src/CEBFShutdown.cpp
    src/CEBFShutdownThreadRegistrator.cpp
    src/CEBFTimer.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    src/CEBFTimer.cpp
    README.md)

message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

add_library(${PROJECT_NAME} SHARED ${EBF_INCLUDE_FILES} ${EBF_SOURCE_FILES})
target_include_directories(${PROJECT_NAME} PRIVATE ${EBF_INCLUDES})
if(EBF_LOG_LEVEL_ENUM)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE EBF_LOG_LEVEL_ENUM=${EBF_LOG_LEVEL_ENUM})
endif()
if(EBF_CALL_WATCHDOG_DIRECTLY)
  target_compile_definitions(${PROJECT_NAME} PRIVATE EBF_CALL_WATCHDOG_DIRECTLY)
endif()
if(EBF_ADD_LOG_CONSOLE_CHANNEL)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE EBF_ADD_LOG_CONSOLE_CHANNEL)
endif()
if(EBF_CALL_WATCHDOG_DIRECTLY)
  target_compile_definitions(${PROJECT_NAME} PRIVATE EBF_CALL_WATCHDOG_DIRECTLY)
endif()

if(MSVC)
  target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
  target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(${PROJECT_NAME} ${EBF_LIBRARIES})

add_subdirectory(example)

if(EBF_BUILD_TESTS)
  enable_testing()

  if(NOT TARGET GTest::gtest)
    find_package(GTest QUIET)

    if(NOT GTest_FOUND)
      message(
        STATUS "GTest not installed, downloading it from the official repo...")
      include(FetchContent)

      fetchcontent_declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest
        GIT_TAG v1.15.2
        FIND_PACKAGE_ARGS NAMES GTest)

      # MSVC only: force GTest to use dynamic CRT (/MD), to match the main
      # project default settings
      set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)

      fetchcontent_makeavailable(googletest)
    else()
      message(STATUS "GTest aready installed, use it")
    endif()
  endif()

  set(TEST_APP_NAMES
      logger-ut framework-ut eventprocessor-ut timer-ut asynctask-ut watchdog-ut
  )

  set(TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
  set(TEST_LIBRARIES ebf GTest::gmock_main ebf_coverage_link)
  message(STATUS "Test includes: ${TEST_INCLUDES}")
  message(STATUS "Test libraries: ${TEST_LIBRARIES}")

  foreach(name ${TEST_APP_NAMES})

    set(TEST_SOURCES test/${name}.cpp)
    add_executable(${name} ${TEST_SOURCES})
    target_include_directories(${name} PRIVATE ${TEST_INCLUDES} ${EBF_INCLUDES})
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_compile_definitions(${name} PRIVATE TEST_PROJECT_NAME="${name}")
    if(WIN32)
      target_link_libraries(${name} ${TEST_LIBRARIES} ${EBF_LIBRARIES} winmm)
    else()
      target_link_libraries(${name} ${TEST_LIBRARIES} ${EBF_LIBRARIES})
    endif()

    include(GoogleTest)
    add_test(${PROJECT_NAME} ${name})

  endforeach()

endif()
