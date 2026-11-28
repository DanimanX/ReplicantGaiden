# Included by the RG_NATIVE branch. The host supplies the f3mem shim.
# (RG_NATIVE=OFF builds the interpreter-only fallback without Taitof3Decomp.)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

get_filename_component(_rg_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
# Taitof3Decomp is a separate repository and is not part of this project's source: point RG_DECOMP_DIR at your own
# checkout (default: the optional submodule external/Taitof3Decomp). Nothing ROM-derived is stored here or shipped.
set(RG_DECOMP_DIR "${_rg_root}/external/Taitof3Decomp" CACHE PATH "Taitof3Decomp checkout used by RG_NATIVE")
if(NOT EXISTS "${RG_DECOMP_DIR}/Makefile" AND EXISTS "${_rg_root}/.gitmodules")
  find_package(Git QUIET)
  if(GIT_FOUND)
    message(STATUS "Fetching the Taitof3Decomp submodule")
    execute_process(COMMAND "${GIT_EXECUTABLE}" submodule update --init --depth 1 external/Taitof3Decomp
                    WORKING_DIRECTORY "${_rg_root}")
  endif()
endif()
if(NOT EXISTS "${RG_DECOMP_DIR}/Makefile" OR NOT EXISTS "${RG_DECOMP_DIR}/work/functions.tsv")
  message(FATAL_ERROR "RG_NATIVE=ON needs a Taitof3Decomp checkout: set -DRG_DECOMP_DIR=<path> "
                      "(or run tools/build_native.sh). Not found: ${RG_DECOMP_DIR}")
endif()
set(_rg_decomp "${RG_DECOMP_DIR}")
set(_rg_generator "${_rg_root}/tools/gen_native_table.py")
set(_rg_table "${CMAKE_CURRENT_BINARY_DIR}/generated/rg_native_table.c")

# Match the production source list in the upstream Makefile. src/test/
# implements the game's service menus, which are live ROM segments.
file(STRINGS "${_rg_decomp}/Makefile" _rg_src_line REGEX "^SRC[ \t]*=")
string(REGEX REPLACE "^SRC[ \t]*=[ \t]*" "" _rg_src_line "${_rg_src_line}")
separate_arguments(_rg_sources UNIX_COMMAND "${_rg_src_line}")
list(REMOVE_ITEM _rg_sources src/common/f3mem.c)
list(FILTER _rg_sources INCLUDE REGEX "^src/.*\\.c$")
list(TRANSFORM _rg_sources PREPEND "${_rg_decomp}/")
file(GLOB _rg_auto CONFIGURE_DEPENDS "${_rg_decomp}/src/auto/*.c")
file(GLOB _rg_segment_sources CONFIGURE_DEPENDS "${_rg_decomp}/src/*/seg_*.c")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${_rg_generator}"
  "${_rg_decomp}/Makefile"
  "${_rg_decomp}/tests/test_fn.c"
  "${_rg_decomp}/tests/test_objects.c"
  "${_rg_decomp}/tests/fn_auto.inc"
  "${_rg_decomp}/src/auto/fn_010172.c"
  "${_rg_decomp}/work/functions.tsv"
  "${_rg_decomp}/work/not_code.tsv"
  ${_rg_segment_sources})

execute_process(
  COMMAND "${Python3_EXECUTABLE}" "${_rg_generator}" "${_rg_decomp}" "${_rg_table}"
  COMMAND_ERROR_IS_FATAL ANY)

add_library(rgnative STATIC "${_rg_table}" ${_rg_sources} ${_rg_auto})
target_compile_features(rgnative PRIVATE c_std_11)
target_compile_options(rgnative PRIVATE -w)
target_include_directories(rgnative
  PUBLIC "${_rg_root}/src/native" "${_rg_decomp}/src/common"
  PRIVATE "${_rg_decomp}")
