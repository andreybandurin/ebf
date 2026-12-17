cmake_minimum_required(VERSION 3.10)
project(ebf)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")
# -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

if(NOT DISABLE_EBF_LOGGING)
  set(DISABLE_EBF_LOGGING TRUE)
endif()
if(NOT DEFINED ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY TRUE)
endif()

message(STATUS "Disable EBF logging: ${DISABLE_EBF_LOGGING}")
message(STATUS "Call watchdog directly: ${ENABLE_EBF_CALL_WATCHDOG_DIRECTLY}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

message(STATUS "C compiler: ${CMAKE_C_COMPILER}")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER}")

set(EBF_INCLUDES inc)
file(GLOB EBF_INCLUDE_FILES "inc/*.h*" "src/*.h*" "inc/sm/*.h*")

set(EBF_SOURCE_FILES
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannel.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceEvent.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    src/CEBFTimer.cpp
    src/TEBFTimerEvent.cpp
    README.md
)

if(DISABLE_EBF_LOGGING)
  add_definitions(-DDISABLE_EBF_LOGGING)
endif()
if(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  add_definitions(-DEBF_CALL_WATCHDOG_DIRECTLY)
endif()

include_directories(${EBF_INCLUDES} ${DEFAULT_INLUDE_DIRS})
list(APPEND EBF_LIBRARIES pthread stdc++)
message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

add_library(${PROJECT_NAME} SHARED ${EBF_INCLUDE_FILES} ${EBF_SOURCE_FILES})
target_link_libraries(${PROJECT_NAME} ${EBF_LIBRARIES})

add_subdirectory(example)
add_subdirectory(googletest)

option(EBF_BUILD_TESTS "Build EBF unit tests" ON)
if(EBF_BUILD_TESTS)
  enable_testing()
#  find_package(GTest REQUIRED)

  add_executable(ebf_logger_tests
      test/CEBFLoggerTest.cpp
  )
  target_include_directories(ebf_logger_tests PRIVATE src inc)

  if(TARGET GTest::gmock)
    set(EBF_GMOCK_TARGET GTest::gmock)
  elseif(TARGET GTest::GMock)
    set(EBF_GMOCK_TARGET GTest::GMock)
  else()
    find_library(EBF_GMOCK_LIBRARY NAMES gmock)
    if(NOT EBF_GMOCK_LIBRARY)
      message(FATAL_ERROR "Google Mock library (gmock) was not found")
    endif()
    set(EBF_GMOCK_TARGET ${EBF_GMOCK_LIBRARY})
  endif()

  if(TARGET GTest::gtest_main)
    set(EBF_GTEST_MAIN_TARGET GTest::gtest_main)
  elseif(TARGET GTest::Main)
    set(EBF_GTEST_MAIN_TARGET GTest::Main)
  else()
    message(FATAL_ERROR "Google Test main target was not found")
  endif()

  target_link_libraries(ebf_logger_tests PRIVATE
      ebf
      ${EBF_GMOCK_TARGET}
      ${EBF_GTEST_MAIN_TARGET}
  )

  add_test(NAME ebf_logger_tests COMMAND ebf_logger_tests)
endif()
