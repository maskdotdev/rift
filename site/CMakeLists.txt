cmake_minimum_required(VERSION 3.22)
project(RiftSite LANGUAGES C CXX)
if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Build the site with python3 site/build.py")
endif()

set(RIFT_PROJECT_DIR "${CMAKE_CURRENT_LIST_DIR}/../examples/lab")
set(RIFT_STRICT ON)
add_compile_options(-flto)
add_subdirectory(.. sdk)
target_compile_definitions(rift_project PRIVATE RIFT_LAB_SITE)
add_executable(site host.cpp home.cpp reader/page.cpp reader/view.cpp reader/playground.cpp reader/spells.cpp reader/lesson.cpp)
rift_target(site)
target_link_libraries(site PRIVATE rift::project rift::agent)
target_link_options(site PRIVATE --no-entry -flto -sENVIRONMENT=web -sFILESYSTEM=0
  -sMODULARIZE=1 -sEXPORT_ES6=1 -sINITIAL_MEMORY=6291456 -sSTACK_SIZE=262144
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString -sDYNAMIC_EXECUTION=0)
set_target_properties(site PROPERTIES OUTPUT_NAME "engine" SUFFIX ".mjs")
