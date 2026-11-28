cmake_minimum_required(VERSION 3.20)
project(ReplicantGaiden VERSION 0.0.2 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(RG_NATIVE "Recompiled game code: link the C routines from Taitof3Decomp (OFF = interpreter-only fallback build)" ON)
if(RG_NATIVE)
  include(cmake/native.cmake)   # defines target rgnative (decompiled routines + generated table)
endif()
option(RG_FETCH_SDL "Download and build SDL3 if no system SDL3 is found" ON)
find_package(SDL3 CONFIG QUIET)
if(NOT SDL3_FOUND)
  if(NOT RG_FETCH_SDL)
    message(FATAL_ERROR "SDL3 not found (install it or configure with -DRG_FETCH_SDL=ON)")
  endif()
  include(FetchContent)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3 URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.0/SDL3-3.4.0.tar.gz)
  FetchContent_MakeAvailable(SDL3)
endif()

# Musashi 68EC020 core (MIT), pre-generated ops in third_party/musashi
add_library(musashi STATIC
  third_party/musashi/m68kcpu.c
  third_party/musashi/m68kops.c
  third_party/musashi/m68kdasm.c
  third_party/musashi/softfloat/softfloat.c)
target_include_directories(musashi PUBLIC third_party/musashi)
target_compile_options(musashi PRIVATE -w)
target_link_libraries(musashi PUBLIC m)
target_compile_definitions(musashi PUBLIC M68K_EMULATE_INT_ACK=1)

add_library(miniz STATIC third_party/miniz/miniz.c)
target_include_directories(miniz PUBLIC third_party/miniz)
target_compile_options(miniz PRIVATE -w)

add_library(f3video STATIC src/video/f3_video.c)
target_include_directories(f3video PUBLIC src/video)
target_compile_options(f3video PRIVATE -Wall -Wextra)

add_executable(replicantgaiden src/host/main.cpp)
target_link_libraries(replicantgaiden PRIVATE SDL3::SDL3 f3machine f3video)
target_compile_options(replicantgaiden PRIVATE -Wall -Wextra)
target_compile_definitions(replicantgaiden PRIVATE RG_VERSION="${PROJECT_VERSION}")

add_library(romset STATIC src/host/romset.c)
target_include_directories(romset PUBLIC src/host)
target_link_libraries(romset PUBLIC miniz)
target_compile_options(romset PRIVATE -Wall -Wextra)

file(GLOB RG_SOUND_SRC src/sound/*.c)
add_library(f3sound STATIC ${RG_SOUND_SRC})
target_include_directories(f3sound PUBLIC src/sound)
target_link_libraries(f3sound PUBLIC musashi)
target_compile_options(f3sound PRIVATE -Wall -Wextra)

add_library(f3machine STATIC src/machine/f3.c src/machine/eeprom93c46.c)
target_include_directories(f3machine PUBLIC src/machine)
target_link_libraries(f3machine PUBLIC f3sound musashi romset)
if(RG_NATIVE)
  set(_rg_prof_c "${CMAKE_BINARY_DIR}/generated/rg_native_profile.c")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/embed_profile.py"
                          "${CMAKE_SOURCE_DIR}/src/native/native_profile.tsv" "${_rg_prof_c}" COMMAND_ERROR_IS_FATAL ANY)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/native/native_profile.tsv")
  target_sources(f3machine PRIVATE src/machine/f3_native.c src/native/f3mem_shim.c "${_rg_prof_c}")
  target_compile_definitions(f3machine PUBLIC RG_NATIVE=1)
  target_compile_definitions(musashi PUBLIC M68K_INSTRUCTION_HOOK=1)
  target_include_directories(f3machine PRIVATE src/native)
  target_link_libraries(f3machine PUBLIC rgnative)
endif()
target_compile_options(f3machine PRIVATE -Wall -Wextra)

add_executable(romcheck tools/romcheck.c)
target_link_libraries(romcheck PRIVATE romset)

add_executable(f3run tools/f3run.c)
target_link_libraries(f3run PRIVATE f3machine)

enable_testing()
add_executable(test_eeprom tests/test_eeprom.c)
target_link_libraries(test_eeprom PRIVATE f3machine)
add_test(NAME eeprom COMMAND test_eeprom)
set_tests_properties(eeprom PROPERTIES PASS_REGULAR_EXPRESSION "eeprom ok")
add_test(NAME no_rom_message COMMAND replicantgaiden)
set_tests_properties(no_rom_message PROPERTIES PASS_REGULAR_EXPRESSION "ROM not found" WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
