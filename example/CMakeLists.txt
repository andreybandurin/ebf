cmake_minimum_required(VERSION 3.10)
project(example)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

list(APPEND EXM_INCLUDES .)

include_directories(${EXM_INCLUDES} ${EBF_INCLUDES} ${DEFAULT_INLUDE_DIRS} "./src")
list(APPEND EXM_LIBRARIES stdc++ ebf)
message(STATUS "Eaxmple includes: ${EBF_INCLUDES}")
message(STATUS "Example libraries: ${EXM_LIBRARIES}")

add_executable(time-event-exit itest.hpp timer-event-exit.cpp itest.cpp)
if(WIN32)
    target_link_libraries(time-event-exit ${EXM_LIBRARIES} winmm)
else()
    target_link_libraries(time-event-exit ${EXM_LIBRARIES})
endif()
