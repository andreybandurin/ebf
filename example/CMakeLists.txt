cmake_minimum_required(VERSION 3.10)
project(example)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread -std=c++0x")
set(CMAKE_BUILD_TYPE "DEBUG")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(EXM_APP_NAMES
    event
    log
    pause-resume
    run
    timer
)

list(APPEND EXM_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${EXM_INCLUDES} ${EBF_INCLUDES} ${DEFAULT_INLUDE_DIRS})
list(APPEND EXM_LIBRARIES stdc++ ebf)
message(STATUS "Example includes: ${EXM_INCLUDES}")
message(STATUS "Example libraries: ${EXM_LIBRARIES}")

foreach(name ${EXM_APP_NAMES})
    set(EXM_SOURCES ${name}.cpp)
    add_executable(${name} ${EXM_SOURCES})
    target_compile_definitions(${name} PRIVATE EXM_PROJECT_NAME="${name}")
if(WIN32)
    target_link_libraries(${name} ${EXM_LIBRARIES} winmm)
else()
    target_link_libraries(${name} ${EXM_LIBRARIES})
endif()
endforeach()

add_executable(asyn-task asyn-task/main.cpp)
target_compile_definitions(asyn-task PRIVATE EXM_PROJECT_NAME="asyn-task")
if(WIN32)
    target_link_libraries(asyn-task ${EXM_LIBRARIES} winmm)
else()
    target_link_libraries(asyn-task ${EXM_LIBRARIES})
endif()
