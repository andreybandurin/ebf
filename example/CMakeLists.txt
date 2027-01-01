if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  cmake_minimum_required(VERSION 3.24)
  project(example LANGUAGES CXX)
endif()

set(EXM_APP_NAMES
    async-task
    event
    logger
    pause-resume
    pause-resume-finite
    run
    run-finite
    run-one-event
    run-all-events
    shutdown
    timer
    watchdog
)

set(EXM_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
set(EXM_LIBRARIES ebf)
if(WIN32)
  list(APPEND EXM_LIBRARIES winmm)
endif()

message(STATUS "Example includes: ${EXM_INCLUDES}")
message(STATUS "Example libraries: ${EXM_LIBRARIES}")

foreach(name IN LISTS EXM_APP_NAMES)
  add_executable(${name} ${name}.cpp)
  # Public headers (inc/) are inherited automatically from 'ebf'
  target_include_directories(${name} PRIVATE ${EXM_INCLUDES})
  target_compile_definitions(${name} PRIVATE EXM_PROJECT_NAME="${name}")
  target_link_libraries(${name} PRIVATE ${EXM_LIBRARIES})
endforeach()
