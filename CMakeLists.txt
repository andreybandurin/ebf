cmake_minimum_required(VERSION 3.10)
project(ebf)

# SET ( CMAKE_C_COMPILER "C:\\msys64\\mingw64\\bin\\gcc.exe" ) SET (
# CMAKE_CXX_COMPILER "C:\\msys64\\mingw64\\bin\\gcc.exe" )

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

if(NOT DEFINED ENABLE_EBF_LOGGING)
  set(ENABLE_EBF_LOGGING TRUE)
endif()
if(NOT EBF_DO_NOT_KILL_MAIN_THREAD)
  set(EBF_DO_NOT_KILL_MAIN_THREAD TRUE)
endif()
if(NOT DEFINED ENABLE_USE_COMPONENT_LOG_SEVERITY)
  set(ENABLE_USE_COMPONENT_LOG_SEVERITY TRUE)
endif()
if(NOT DEFINED ENABLE_CALL_WATCHDOG_DIRECTLY)
  set(ENABLE_CALL_WATCHDOG_DIRECTLY TRUE)
endif()

message(STATUS "EBF logging enabled: ${ENABLE_EBF_LOGGING}")
message(STATUS "Do not kill main thread: ${EBF_DO_NOT_KILL_MAIN_THREAD}")
message(
  STATUS "Use component log severity: ${ENABLE_USE_COMPONENT_LOG_SEVERITY}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

list(APPEND EBF_INCLUDES inc)
file(GLOB EBF_INCLUDE_FILES "inc/*.h*" "src/*.h*")
file(GLOB EBF_SM_INCLUDE_FILES "inc/sm/*.h*")
set(EBF_SOURCE_FILES
    src/CEBFEventProcessor.cpp
    src/CEBFramework.cpp
    src/CEBFLogChannelUART.cpp
    src/CEBFLogger.cpp
    src/CEBFServiceEvent.cpp
    src/CEBFTimerMgr.cpp
    src/CEBFWatchdog.cpp
    src/TEBFTimerEvent.cpp
    # src/EBFSM.cpp
    # src/IEBFFramework.cpp
)

if(ENABLE_EBF_LOGGING)
  add_definitions(-DENABLE_EBF_LOGGING)
endif()
if(EBF_DO_NOT_KILL_MAIN_THREAD)
  add_definitions(-DEBF_DO_NOT_KILL_MAIN_THREAD)
endif()
if(USE_COMPONENT_LOG_SEVERITY)
  add_definitions(-DUSE_COMPONENT_LOG_SEVERITY)
endif()
if(ENABLE_CALL_WATCHDOG_DIRECTLY)
  add_definitions(-DCALL_WATCHDOG_DIRECTLY)
endif()

include_directories(${EBF_INCLUDES} ${DEFAULT_INLUDE_DIRS} "./src")
list(APPEND EBF_LIBRARIES pthread stdc++)
message(STATUS "EBF includes: ${EBF_INCLUDES}")
message(STATUS "EBF libraries: ${EBF_LIBRARIES}")

add_library(ebf SHARED ${EBF_INCLUDE_FILES} ${EBF_SM_INCLUDE_FILES}
                       ${EBF_SOURCE_FILES})
target_link_libraries(ebf ${EBF_LIBRARIES})
