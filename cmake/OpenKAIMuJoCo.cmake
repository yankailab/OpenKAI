# MuJoCo 4.1 exports only the physics library in its installed CMake package.
# Use the matching headers, libraries and compiled materials from its build tree.
openkai_clone(mujoco https://github.com/google-deepmind/mujoco.git TAG 4.1.0)
openkai_build(mujoco NO_INSTALL ARGS
  "-DCMAKE_CXX_FLAGS=-Wno-error=deprecated-declarations -Wno-error=pedantic"
  -DCMAKE_EXE_LINKER_FLAGS=-Wl,--no-as-needed
  -DCMAKE_INTERPROCEDURAL_OPTIMIZATION=OFF
  -DUSE_STATIC_LIBCXX=OFF
  -DMUJOCO_USE_FILAMENT=ON
  -DMUJOCO_BUILD_STUDIO=ON
  -DMUJOCO_BUILD_EXAMPLES=ON
  -DMUJOCO_BUILD_SIMULATE=OFF
  -DMUJOCO_BUILD_TESTS=OFF
  -DMUJOCO_TEST_PYTHON_UTIL=OFF
  -DFILAMENT_SUPPORTS_VULKAN=ON
  -DFILAMENT_SUPPORTS_WAYLAND=OFF
  -DFILAMENT_BUILD_TESTING=OFF)
set(MUJOCO_DIR "${OPENKAI_3RDPARTY}/mujoco")
set(MUJOCO_BUILD_DIR "${OPENKAI_3RDPARTY}/build/mujoco")
list(APPEND OpenKAI_install_rpath "${MUJOCO_BUILD_DIR}/lib")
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
    message(FATAL_ERROR "The local MuJoCo/Filament build did not produce ${path}")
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
