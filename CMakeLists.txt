cmake_minimum_required(VERSION 3.20)
project(ReplicantGaiden C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(RG_NATIVE "Link native C from external/Taitof3Decomp (ROM-derived, local builds only)" OFF)
find_package(SDL3 REQUIRED CONFIG)

# Musashi 68EC020 core (MIT), pre-generated ops in third_party/musashi
add_library(musashi STATIC
  third_party/musashi/m68kcpu.c
  third_party/musashi/m68kops.c
  third_party/musashi/m68kdasm.c
  third_party/musashi/softfloat/softfloat.c)
target_include_directories(musashi PUBLIC third_party/musashi)
target_compile_options(musashi PRIVATE -w)
target_link_libraries(musashi PUBLIC m)

add_library(miniz STATIC third_party/miniz/miniz.c)
target_include_directories(miniz PUBLIC third_party/miniz)
target_compile_options(miniz PRIVATE -w)

add_library(f3video STATIC src/video/f3_video.c)
target_include_directories(f3video PUBLIC src/video)
target_compile_options(f3video PRIVATE -Wall -Wextra)

add_executable(replicantgaiden src/host/main.cpp)
target_link_libraries(replicantgaiden PRIVATE SDL3::SDL3 f3machine f3video)
target_compile_options(replicantgaiden PRIVATE -Wall -Wextra)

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
target_compile_options(f3machine PRIVATE -Wall -Wextra)

add_executable(romcheck tools/romcheck.c)
target_link_libraries(romcheck PRIVATE romset)

add_executable(f3run tools/f3run.c)
target_link_libraries(f3run PRIVATE f3machine)
