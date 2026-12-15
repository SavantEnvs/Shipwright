# Builds libultraship (the Shipwright submodule), SoH's resource importers (soh/soh/resource) and the
# fuzz harnesses in mayhem/harnesses.
# Driven by mayhem/build.sh; flags (sanitizers, -gdwarf-3, -fsanitize=fuzzer) come from the cache.
cmake_minimum_required(VERSION 3.26)
project(shipwright_mayhem C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

# SoH's CVar prefixes (upstream's own CMake/soh-cvars.cmake) and GBI microcode, as the top-level
# CMakeLists.txt sets them for the soh executable.
include(${CMAKE_CURRENT_SOURCE_DIR}/../CMake/soh-cvars.cmake)
add_compile_definitions(F3DEX_GBI_2)

add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../libultraship ${CMAKE_BINARY_DIR}/libultraship)

set(FUZZ_ENGINE "" CACHE STRING "libFuzzer link flag (empty: build only the test suite)")
set(STANDALONE_MAIN_OBJ "" CACHE FILEPATH "Pre-compiled StandaloneFuzzTargetMain object")
set(LSAN_OFF_OBJ "" CACHE FILEPATH "Pre-compiled mayhem/lsan_off.cc object")
set(FUZZ_OUT_DIR "" CACHE PATH "Where the fuzz binaries are copied")

# SoH's resource importers + types, compiled as the soh executable compiles them.
# AudioSampleFactory is left out: it needs dr_libs (soh's FetchContent) for its wav/mp3 decoders.
set(SOH ${CMAKE_CURRENT_SOURCE_DIR}/../soh)
file(GLOB_RECURSE SOH_RESOURCE_SRC CONFIGURE_DEPENDS ${SOH}/soh/resource/*.cpp)
list(FILTER SOH_RESOURCE_SRC EXCLUDE REGEX "AudioSampleFactory\\.cpp$")
add_library(soh_resource STATIC ${SOH_RESOURCE_SRC})
target_include_directories(soh_resource PUBLIC ${SOH}/include ${SOH}/src ${SOH}/assets ${SOH} ${SOH}/soh)
target_link_libraries(soh_resource PUBLIC libultraship)

if(FUZZ_ENGINE)
    foreach(h fuzz_o2r fuzz_resource fuzz_soh_resource)
        set(libs libultraship)
        if(h STREQUAL "fuzz_soh_resource")
            set(libs soh_resource libultraship)
            set(extra harnesses/soh_game_globals.c)
        else()
            set(extra)
        endif()
        add_executable(${h} harnesses/${h}.cpp ${extra} ${LSAN_OFF_OBJ})
        target_link_libraries(${h} PRIVATE ${libs})
        target_link_options(${h} PRIVATE ${FUZZ_ENGINE})
        add_executable(${h}-standalone harnesses/${h}.cpp ${extra} ${LSAN_OFF_OBJ} ${STANDALONE_MAIN_OBJ})
        target_link_libraries(${h}-standalone PRIVATE ${libs})
        if(FUZZ_OUT_DIR)
            set_target_properties(${h} ${h}-standalone PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${FUZZ_OUT_DIR})
        endif()
    endforeach()
endif()
