cmake_minimum_required(VERSION 3.10)
project(ebf LANGUAGES C CXX)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

set(THREADS_PREFER_PTHREAD_FLAG ON)
find_package(Threads REQUIRED)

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
      "Invalid value EBF_LOG_LEVEL='${EBF_LOG_LEVEL}'. Allowed ones: ${ALLOWED_LOG_LEVELS}"
  )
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

if(NOT DEFINED ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY TRUE)
endif()

message(STATUS "EBF logging level: ${EBF_LOG_LEVEL_ENUM}")
message(STATUS "Call watchdog directly: ${ENABLE_EBF_CALL_WATCHDOG_DIRECTLY}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

message(STATUS "C compiler: ${CMAKE_C_COMPILER}")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER}")

set(EBF_INCLUDES inc src)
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
    README.md)

include_directories(${EBF_INCLUDES} ${DEFAULT_INLUDE_DIRS})
list(APPEND EBF_LIBRARIES Threads::Threads stdc++)
message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

add_library(${PROJECT_NAME} SHARED ${EBF_INCLUDE_FILES} ${EBF_SOURCE_FILES})
if(EBF_LOG_LEVEL_ENUM)
  target_compile_definitions(
    ${PROJECT_NAME}
    PRIVATE EBF_LOG_LEVEL_ENUM=${EBF_LOG_LEVEL_ENUM})
endif()
if(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  target_compile_definitions(${PROJECT_NAME} PRIVATE EBF_CALL_WATCHDOG_DIRECTLY)
endif()

if(MSVC)
  target_compile_options(${PROJECT_NAME} PRIVATE /W4)
else()
  target_compile_options(${PROJECT_NAME} PRIVATE -Wall -Wextra -Wpedantic)
endif()
target_link_libraries(${PROJECT_NAME} ${EBF_LIBRARIES})

add_subdirectory(example)
