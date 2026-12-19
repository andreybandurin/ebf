cmake_minimum_required(VERSION 3.10)
project(ebf)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

if(NOT DEFINED DISABLE_EBF_LOGGING)
  set(DISABLE_EBF_LOGGING TRUE)
endif()
if(NOT DEFINED ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY TRUE)
endif()
if(NOT DEFINED EBF_ASYN_TASK_THREAD_POOL_SIZE)
  set(EBF_ASYN_TASK_THREAD_POOL_SIZE 2)
elseif(EBF_ASYN_TASK_THREAD_POOL_SIZE LESS 1
       OR EBF_ASYN_TASK_THREAD_POOL_SIZE GREATER 10)
  message(
    FATAL_ERROR
      "EBF_ASYN_TASK_THREAD_POOL_SIZE must be between"
      " 1 and 10, got: ${EBF_ASYN_TASK_THREAD_POOL_SIZE}")
endif()

message(STATUS "Disable EBF logging: ${DISABLE_EBF_LOGGING}")
message(STATUS "Call watchdog directly: ${ENABLE_EBF_CALL_WATCHDOG_DIRECTLY}")
message(STATUS "Async task thread pool size: ${EBF_ASYN_TASK_THREAD_POOL_SIZE}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

message(STATUS "C compiler: ${CMAKE_C_COMPILER}")
message(STATUS "C++ compiler: ${CMAKE_CXX_COMPILER}")

set(EBF_INCLUDES inc)
file(GLOB EBF_INCLUDE_FILES "inc/*.h*" "src/*.h*" "inc/sm/*.h*")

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
    README.md)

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
target_compile_definitions(
  ${PROJECT_NAME}
  PRIVATE EBF_ASYN_TASK_THREAD_POOL_SIZE=${EBF_ASYN_TASK_THREAD_POOL_SIZE})

add_subdirectory(example)
