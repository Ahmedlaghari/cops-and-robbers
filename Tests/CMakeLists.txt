# Builds CopsCore, its tests and the experiment, all without Unreal.
cmake_minimum_required(VERSION 3.20)
project(CopsCoreTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
    # /MP compiles several files at once, one per processor core.
    add_compile_options(/W4 /WX /permissive- /MP)
endif()

set(CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../Source/CopsCore")
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS "${CORE_DIR}/Private/*.cpp")
list(FILTER CORE_SOURCES EXCLUDE REGEX "CopsCoreModule\\.cpp$")
add_library(CopsCore STATIC ${CORE_SOURCES})
target_include_directories(CopsCore PUBLIC "${CORE_DIR}/Public")

file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/*.cpp")
add_executable(CopsCoreTests ${TEST_SOURCES})
target_link_libraries(CopsCoreTests PRIVATE CopsCore)

add_executable(Experiment "${CMAKE_CURRENT_SOURCE_DIR}/../Experiments/Experiment.cpp")
target_link_libraries(Experiment PRIVATE CopsCore)
