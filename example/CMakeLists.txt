cmake_minimum_required(VERSION 3.10)
project(example)

set(QT_CREATOR_ENABLE_MAINTENANCE_TOOL_PROVIDER OFF)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_BUILD_TYPE "DEBUG")
find_package(Threads REQUIRED)

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

set(EXM_APP_NAMES
    async-task
    event
    log
    pause-resume
    run
    timer
)

set(EXM_INCLUDES ${CMAKE_CURRENT_SOURCE_DIR})
set(EXM_LIBRARIES ebf)
message(STATUS "Example includes: ${EXM_INCLUDES}")
message(STATUS "Example libraries: ${EXM_LIBRARIES}")

foreach(name ${EXM_APP_NAMES})

  set(EXM_SOURCES ${name}.cpp)
  add_executable(${name} ${EXM_SOURCES})
  target_include_directories(${name} PRIVATE ${TEST_INCLUDES} ${EBF_INCLUDES})
  target_compile_features(${name} PRIVATE cxx_std_17)
  target_compile_definitions(${name} PRIVATE EXM_PROJECT_NAME="${name}")
  if(WIN32)
    target_link_libraries(${name} ${EXM_LIBRARIES} ${EBF_LIBRARIES} winmm)
  else()
    target_link_libraries(${name} ${EXM_LIBRARIES} ${EBF_LIBRARIES})
  endif()

endforeach()
