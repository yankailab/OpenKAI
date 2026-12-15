# MuJoCo 4.1 exports only the physics library in its installed CMake package.
# Use the matching headers, libraries and compiled materials from its build tree.
set(MUJOCO_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../mujoco" CACHE PATH "MuJoCo source directory")
set(MUJOCO_BUILD_DIR "" CACHE PATH "MuJoCo build directory (defaults to MUJOCO_DIR/build)")
if(NOT MUJOCO_BUILD_DIR)
  set(MUJOCO_BUILD_DIR "${MUJOCO_DIR}/build")
endif()
set(MUJOCO_ASSETS "${MUJOCO_BUILD_DIR}/src/render/filament/assets")

# Static link order from MuJoCo's render sample. Use full paths to avoid picking
# up unrelated system libraries such as libmath, libutils or libzstd.
set(MUJOCO_LIBRARIES "")
foreach(name IN ITEMS mujoco_filament dear_imgui ktxreader filament backend
    bluegl bluevk filaflat smol-v filabridge image math utils basis_transcoder zstd)
  list(APPEND MUJOCO_LIBRARIES "${MUJOCO_BUILD_DIR}/lib/lib${name}.a")
endforeach()
list(APPEND MUJOCO_LIBRARIES "${MUJOCO_BUILD_DIR}/lib/libmujoco.so")

foreach(path IN ITEMS "${MUJOCO_DIR}/include/mujoco/mujoco.h"
    "${MUJOCO_DIR}/include/mujoco/mjrfilament.h"
    "${MUJOCO_ASSETS}/pbr.filamat" "${MUJOCO_ASSETS}/ibl.ktx" ${MUJOCO_LIBRARIES})
  if(NOT EXISTS "${path}")
    message(FATAL_ERROR "USE_MUJOCO requires ${path}. Check MUJOCO_DIR and MUJOCO_BUILD_DIR "
      "and build MuJoCo with Filament and Vulkan as described in docs/sim/MuJoCo.md.")
  endif()
endforeach()

message(STATUS "MuJoCo with Filament: ${MUJOCO_BUILD_DIR}")
target_compile_definitions(OpenKAI PUBLIC USE_MUJOCO)
target_include_directories(OpenKAI SYSTEM PRIVATE "${MUJOCO_DIR}/include" "${MUJOCO_DIR}/src")
# Keep the renderer archives private to the shared library.
set_property(TARGET OpenKAI APPEND PROPERTY LINK_LIBRARIES ${MUJOCO_LIBRARIES} ${CMAKE_DL_LIBS})
# Pull in the renderer even before any simulator module calls the API.
target_link_options(OpenKAI PRIVATE "LINKER:--require-defined=mjrf_createContext")

add_custom_command(TARGET OpenKAI POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory "${MUJOCO_ASSETS}" "$<TARGET_FILE_DIR:OpenKAI>/assets"
  VERBATIM)
install(DIRECTORY "${MUJOCO_ASSETS}" DESTINATION "${CMAKE_INSTALL_BINDIR}")
