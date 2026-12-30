cmake_minimum_required(VERSION 3.20)
project(MapWalker LANGUAGES CXX)
find_package(CURL REQUIRED)
find_package(PNG REQUIRED)
find_package(libjpeg-turbo CONFIG REQUIRED)
find_path(BOOST_INCLUDE_DIR boost/property_tree/json_parser.hpp REQUIRED)
find_package(pugixml CONFIG REQUIRED)
find_package(raylib CONFIG QUIET)
if(NOT TARGET raylib)
  find_library(RAYLIB_LIB raylib REQUIRED)
  find_path(RAYLIB_HEADERS raylib.h REQUIRED)
  add_library(raylib UNKNOWN IMPORTED)
  set_target_properties(raylib PROPERTIES IMPORTED_LOCATION "${RAYLIB_LIB}" INTERFACE_INCLUDE_DIRECTORIES "${RAYLIB_HEADERS}")
  if(WIN32)
    target_link_libraries(raylib INTERFACE winmm gdi32 opengl32 user32 shell32)
  endif()
endif()
add_executable(MapWalker main.cpp facades.cpp vision.cpp navigation.cpp encounter.cpp character.cpp zombies.cpp world.cpp architecture.cpp laguna.cpp plaza.cpp lighting.cpp landscape.cpp terrain.cpp streaming.cpp)
target_sources(MapWalker PRIVATE relay.cpp voice.cpp online.cpp weather.cpp steam_library.cpp creator_kit.cpp vehicle.cpp)
target_include_directories(MapWalker PRIVATE "${BOOST_INCLUDE_DIR}")
target_compile_features(MapWalker PRIVATE cxx_std_17)
target_link_libraries(MapWalker PRIVATE raylib PNG::PNG CURL::libcurl pugixml::pugixml
  $<IF:$<TARGET_EXISTS:libjpeg-turbo::turbojpeg>,libjpeg-turbo::turbojpeg,libjpeg-turbo::turbojpeg-static>)
include(SceneryVision.cmake)
add_custom_target(TenerifeSurvey
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/tenerife.bin" "$<TARGET_FILE_DIR:MapWalker>/tenerife.bin"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/santa-cruz-coast.osm" "$<TARGET_FILE_DIR:MapWalker>/santa-cruz-coast.osm"
  VERBATIM)
add_dependencies(MapWalker TenerifeSurvey)
enable_testing()
add_test(NAME world COMMAND MapWalker --test)

set(ZOMBIE_MODELS)
foreach(name Shiver Haze Chime Shroud Murk MunicipalPatrol MetropolitanResponse RuralGuard)
  list(APPEND ZOMBIE_MODELS "${CMAKE_CURRENT_SOURCE_DIR}/assets/zombies/${name}.glb")
endforeach()
add_custom_target(ZombieModels
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MapWalker>/zombies"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${ZOMBIE_MODELS} "$<TARGET_FILE_DIR:MapWalker>/zombies"
  VERBATIM)
add_custom_target(CharacterKit
  COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:MapWalker>/CharacterKit"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Flux.blend"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/export_character.py"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/CharacterKit.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/AGENT.md"
    "$<TARGET_FILE_DIR:MapWalker>/CharacterKit"
  VERBATIM)
add_dependencies(MapWalker CharacterKit)
add_dependencies(MapWalker ZombieModels)

if(WIN32)
  target_sources(MapWalker PRIVATE update.cpp)
  target_link_libraries(MapWalker PRIVATE bcrypt winmm advapi32 shell32 user32 ole32 uuid)
  file(GENERATE OUTPUT "$<TARGET_FILE_DIR:MapWalker>/ZombieGallery.cmd"
       CONTENT [=[@echo off
"%~dp0MapWalker.exe" --zombies
]=])
endif()
