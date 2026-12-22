cmake_minimum_required(VERSION 3.10)
project(ebf)

set(QT_CREATOR_ENABLE_MAINTENANCE_TOOL_PROVIDER OFF)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE "DEBUG")
find_package(Threads REQUIRED)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(NOT DEFINED DISABLE_EBF_LOGGING)
  set(DISABLE_EBF_LOGGING TRUE)
endif()
if(NOT DEFINED ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY FALSE)
endif()

message(STATUS "Disable EBF logging: ${DISABLE_EBF_LOGGING}")
message(STATUS "Call watchdog directly: ${ENABLE_EBF_CALL_WATCHDOG_DIRECTLY}")

if(DISABLE_EBF_LOGGING)
  add_definitions(-DDISABLE_EBF_LOGGING)
endif()
if(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  add_definitions(-DEBF_CALL_WATCHDOG_DIRECTLY)
endif()

set(EBF_INCLUDES ${CMAKE_SOURCE_DIR}/inc ${CMAKE_SOURCE_DIR}/src)
set(EBF_LIBRARIES Threads::Threads stdc++)
set(EBF_SOURCE_FILES
    src/CEBFAsyncTaskProcessor.cpp
    src/CEBFAsyncTaskThread.cpp
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannel.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceEvent.cpp
    src/CEBFTimer.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    src/CEBFTimer.cpp
    README.md)

message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

add_library(${PROJECT_NAME} SHARED ${EBF_SOURCE_FILES})
target_include_directories(${PROJECT_NAME} PRIVATE ${EBF_INCLUDES})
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

      FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest
        GIT_TAG v1.15.2
        FIND_PACKAGE_ARGS NAMES GTest)

      # MSVC only: force GTest to use dynamic CRT (/MD), to match the main
      # project default settings
      set(gtest_force_shared_crt
          ON
          CACHE BOOL "" FORCE)

      FetchContent_MakeAvailable(googletest)
    else()
      message(STATUS "GTest aready installed, use it")
    endif()
  endif()

  set(TEST_APP_NAMES logger-ut)

  list(APPEND TEST_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
  list(APPEND TEST_LIBRARIES ebf GTest::gmock_main)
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

    # add_test(NAME ${name} COMMAND ${name})
    include(GoogleTest)
    gtest_discover_tests(${name})

  endforeach()

endif()
