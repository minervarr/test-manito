# SPDX-License-Identifier: AGPL-3.0-or-later
# test_Manito: every test, probe and size probe of Manito. The program lives in a SIBLING repository
# (src_Manito); the documentation in another (doc_Manito). The engines it needs (src_VkCanvasLbLaw,
# src_VulkanFontEngine, src_VkCompute) are siblings of src_Manito, and the shared framework test
# canvas_records_test comes from test_VkCanvasLbLaw. Nothing is nested; override the paths with the cache
# variables below.
#
#   cmake -S test_Manito -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
#   cmake --build build && ctest --test-dir build --output-on-failure
#
# The GPU/NVENC/ffmpeg/Manim-reference tests skip themselves (exit 77) when their environment is missing.
cmake_minimum_required(VERSION 3.22)
project(manito_tests LANGUAGES C CXX)

set(MANITO_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src_Manito" CACHE PATH
    "Path of the program repository (src_Manito)")
set(MANITO_DOC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../doc_Manito" CACHE PATH
    "Path of the documentation repository (doc_Manito); informational only, no test reads it")
set(MANITO_VKCANVAS_TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../test_VkCanvasLbLaw" CACHE PATH
    "Path of test_VkCanvasLbLaw (it owns core canvas_records_test.cc)")
get_filename_component(MANITO_SRC_DIR "${MANITO_SRC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
get_filename_component(MANITO_VKCANVAS_TEST_DIR "${MANITO_VKCANVAS_TEST_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
if(NOT EXISTS "${MANITO_SRC_DIR}/CMakeLists.txt")
  message(FATAL_ERROR
    "test_Manito: the program (src_Manito) was not found at '${MANITO_SRC_DIR}'.\n"
    "Place src_Manito next to test_Manito, or pass -DMANITO_SRC_DIR=/path/to/src_Manito.")
endif()
if(NOT EXISTS "${MANITO_VKCANVAS_TEST_DIR}/tests/core/canvas_records_test.cc")
  message(FATAL_ERROR
    "test_Manito: test_VkCanvasLbLaw was not found at '${MANITO_VKCANVAS_TEST_DIR}' (needed for canvas_records_test).\n"
    "Place it next to test_Manito, or pass -DMANITO_VKCANVAS_TEST_DIR=/path/to/test_VkCanvasLbLaw.")
endif()

# Same defaults as the original top level, but Debug (the original was built Debug for the baseline).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
enable_testing()

# The whole program: manito, manito_* libraries, shaders. Its sibling engines are found from src_Manito
# (bundled submodules src_Manito/src_VkCanvasLbLaw, its nested src_VulkanFontEngine, src_Manito/src_VkCompute); -DVK_CANVAS_DIR= etc. override.
add_subdirectory("${MANITO_SRC_DIR}" manito_src)

set(_T "${CMAKE_CURRENT_SOURCE_DIR}")

# ---- The `manito` command line (developer tool: renders a registered scene to video) ---------------
add_executable(manito ${_T}/cli/src/main.cc)
target_link_libraries(manito PRIVATE manito_scenes manito_render manito_video manito_parte manito_tex)

# ---- engines/anim -----------------------------------------------------------
foreach(t rate timeline tween)
  add_executable(anim_${t}_test ${_T}/engines/anim/tests/anim_${t}_test.cc)
  target_link_libraries(anim_${t}_test PRIVATE manito_anim)
  add_test(NAME anim_${t}_test COMMAND anim_${t}_test)
endforeach()

# ---- engines/path -----------------------------------------------------------
foreach(t path svg_path sample)
  add_executable(path_${t}_test ${_T}/engines/path/tests/path_${t}_test.cc)
  target_link_libraries(path_${t}_test PRIVATE manito_path)
  add_test(NAME path_${t}_test COMMAND path_${t}_test)
endforeach()

# ---- engines/tex ------------------------------------------------------------
foreach(t svg_doc text mathtex font_select exact_coverage)
  add_executable(tex_${t}_test ${_T}/engines/tex/tests/tex_${t}_test.cc)
  target_link_libraries(tex_${t}_test PRIVATE manito_tex)
  add_test(NAME tex_${t}_test COMMAND tex_${t}_test)
endforeach()

# ---- engines/scene ----------------------------------------------------------
add_executable(scene_scene_test ${_T}/engines/scene/tests/scene_scene_test.cc)
target_link_libraries(scene_scene_test PRIVATE manito_scene)
add_test(NAME scene_scene_test COMMAND scene_scene_test)

# ---- engines/video ----------------------------------------------------------
add_executable(video_video_test ${_T}/engines/video/tests/video_video_test.cc)
target_link_libraries(video_video_test PRIVATE manito_video)
add_test(NAME video_video_test COMMAND video_video_test)
# NVENC HEVC upload + lossless master (needs an NVIDIA GPU; skips with 77).
add_executable(video_nvenc_test ${_T}/engines/video/tests/video_nvenc_test.cc)
target_link_libraries(video_nvenc_test PRIVATE manito_video)
add_test(NAME video_nvenc_test COMMAND video_nvenc_test)
set_tests_properties(video_nvenc_test PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 120)

# ---- engines/render (needs a Vulkan device; skips with 77) -----------------------
add_executable(render_probe ${_T}/engines/render/tests/render_probe.cc)
target_link_libraries(render_probe PRIVATE manito_render)
add_executable(render_blend_probe ${_T}/engines/render/tests/render_blend_probe.cc)
target_link_libraries(render_blend_probe PRIVATE manito_render)
add_test(NAME render_blend_probe COMMAND render_blend_probe)
set_tests_properties(render_blend_probe PROPERTIES SKIP_RETURN_CODE 77)

# ---- engines/parte ----------------------------------------------------------
# Compares two part files pixel by pixel (cross-GPU measurements, verification).
add_executable(parte_cmp ${_T}/engines/parte/tests/parte_cmp.cc)
target_link_libraries(parte_cmp PRIVATE manito_parte)
foreach(t parte_format_test parte_join_test parte_resume_test parte_reject_test)
  add_executable(${t} ${_T}/engines/parte/tests/${t}.cc)
  target_link_libraries(${t} PRIVATE manito_parte)
  add_test(NAME ${t} COMMAND ${t})
  set_tests_properties(${t} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300)
endforeach()

# ---- Framework CPU test for the emitted records (includes fillPolygons, item A2) ---------------
add_executable(canvas_records_test ${MANITO_VKCANVAS_TEST_DIR}/tests/core/canvas_records_test.cc)
target_link_libraries(canvas_records_test PRIVATE vk_canvas_draw)
add_test(NAME canvas_records_test COMMAND canvas_records_test)

# ---- Size probes (roadmap rule 5): cmake -DMANITO_SIZE_PROBES=ON, then engines/<e>/dev/size/size.sh <build-dir>
option(MANITO_SIZE_PROBES "Build the size probes" OFF)
if(MANITO_SIZE_PROBES)
  foreach(spec "anim:none rate timeline" "path:none flatten svg" "tex:none text math"
               "scene:none scene" "video:none quality writer" "render:none renderer")
    string(REGEX REPLACE ":.*" "" e "${spec}")
    string(REGEX REPLACE "^[^:]*:" "" plist "${spec}")
    separate_arguments(plist)
    foreach(p ${plist})
      add_executable(size_${e}_${p} EXCLUDE_FROM_ALL ${_T}/engines/${e}/dev/size/probe_${p}.cc)
      target_link_libraries(size_${e}_${p} PRIVATE manito_${e})
      target_compile_options(size_${e}_${p} PRIVATE -Os -ffunction-sections -fdata-sections)
      target_link_options(size_${e}_${p} PRIVATE -Wl,--gc-sections -s)
    endforeach()
  endforeach()
endif()

# ---- Python end-to-end tests (render real scenes; skip with 77 without ffmpeg/frames) -------
# M3: render FibonacciSpiral and compare decoded frames with Manim's render (tests/reference/). Slow.
find_package(Python3 COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(NAME m3_fibonacci COMMAND ${Python3_EXECUTABLE}
    ${_T}/tests/m3/compare_fibonacci.py --manito $<TARGET_FILE:manito>)
  set_tests_properties(m3_fibonacci PROPERTIES SKIP_RETURN_CODE 77 LABELS slow TIMEOUT 900)
  # Same output twice, cold then warm LaTeX cache (about 10 s).
  add_test(NAME determinism COMMAND ${Python3_EXECUTABLE}
    ${_T}/tests/determinism/determinism.py --manito $<TARGET_FILE:manito>)
  set_tests_properties(determinism PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  add_test(NAME scene_quadratic COMMAND ${Python3_EXECUTABLE}
    ${_T}/tests/scenes/quadratic_scene.py --manito $<TARGET_FILE:manito>)
  set_tests_properties(scene_quadratic PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  add_test(NAME scene_graph COMMAND ${Python3_EXECUTABLE}
    ${_T}/tests/scenes/graph_scene.py --manito $<TARGET_FILE:manito>)
  set_tests_properties(scene_graph PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
  # manito -j3 gives the same frame hashes as -j1.
  add_test(NAME parallel_render COMMAND ${Python3_EXECUTABLE}
    ${_T}/tests/scenes/parallel_render.py --manito $<TARGET_FILE:manito>)
  set_tests_properties(parallel_render PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 900)
endif()
