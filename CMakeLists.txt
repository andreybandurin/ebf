cmake_minimum_required(VERSION 3.10)
project(ebf)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

if(NOT DISABLE_EBF_LOGGING)
  set(DISABLE_EBF_LOGGING FALSE)
endif()
if(NOT ENABLE_EBF_DO_NOT_KILL_MAIN_THREAD)
  set(ENABLE_EBF_DO_NOT_KILL_MAIN_THREAD FALSE)
endif()
if(NOT DEFINED ENABLE_EBF_USE_COMPONENT_LOG_SEVERITY)
  set(ENABLE_EBF_USE_COMPONENT_LOG_SEVERITY TRUE)
endif()
if(NOT DEFINED ENABLE_EBF_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_EBF_CALL_WATCHDOG_DIRECTLY TRUE)
endif()

message(STATUS "Disable EBF logging: ${DISABLE_EBF_LOGGING}")
message(STATUS "Do not kill main thread: ${ENABLE_EBF_DO_NOT_KILL_MAIN_THREAD}")
message(
  STATUS "Use component log severity: ${ENABLE_EBF_USE_COMPONENT_LOG_SEVERITY}")
message(STATUS "Call watchdog directly: ${ENABLE_EBF_CALL_WATCHDOG_DIRECTLY}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(EBF_INCLUDES inc)
file(GLOB EBF_INCLUDE_FILES "inc/*.h*" "src/*.h*" "inc/sm/*.h*")

set(EBF_SOURCE_FILES
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannelUART.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceEvent.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    src/TEBFTimerEvent.cpp
)

if(DISABLE_EBF_LOGGING)
  add_definitions(-DDISABLE_EBF_LOGGING)
endif()
if(ENABLE_EBF_DO_NOT_KILL_MAIN_THREAD)
  add_definitions(-DEBF_DO_NOT_KILL_MAIN_THREAD)
endif()
if(ENABLE_EBF_USE_COMPONENT_LOG_SEVERITY)
  add_definitions(-DEBF_USE_COMPONENT_LOG_SEVERITY)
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
