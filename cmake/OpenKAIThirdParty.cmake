# Configure upstream projects in isolation. Their installed config files and
# imported targets need to exist before OpenKAI calls find_package().
find_package(Git REQUIRED)
set(OPENKAI_3RDPARTY "${PROJECT_SOURCE_DIR}/3rdparty")
set(OPENKAI_PREFIX "${OPENKAI_3RDPARTY}/install")
file(MAKE_DIRECTORY "${OPENKAI_3RDPARTY}")
# Multiple OpenKAI build directories share the same dependency trees.
file(LOCK "${OPENKAI_3RDPARTY}/configure.lock")
list(PREPEND CMAKE_PREFIX_PATH "${OPENKAI_PREFIX}")

set(default_jobs "$ENV{CMAKE_BUILD_PARALLEL_LEVEL}")
if(NOT default_jobs)
  set(default_jobs 4)
endif()
set(OPENKAI_JOBS "${default_jobs}" CACHE STRING "Parallel jobs for third-party builds")

function(openkai_run directory)
  execute_process(COMMAND ${ARGN} WORKING_DIRECTORY "${directory}" RESULT_VARIABLE result)
  if(NOT result STREQUAL "0")
    string(JOIN " " command ${ARGN})
    message(FATAL_ERROR "In ${directory}, command failed (${result}): ${command}")
  endif()
endfunction()

function(openkai_clone name url)
  cmake_parse_arguments(GIT "RECURSIVE" "TAG" "" ${ARGN})
  set(src "${OPENKAI_3RDPARTY}/${name}")
  if(NOT EXISTS "${src}/.git")
    set(options --depth 1)
    if(GIT_TAG)
      list(APPEND options --branch "${GIT_TAG}")
    endif()
    if(GIT_RECURSIVE)
      list(APPEND options --recurse-submodules --shallow-submodules)
    endif()
    openkai_run("${OPENKAI_3RDPARTY}" "${GIT_EXECUTABLE}" clone ${options} "${url}" "${name}")
  elseif(GIT_RECURSIVE)
    # Retry interrupted submodule downloads.
    openkai_run("${src}" "${GIT_EXECUTABLE}" submodule update --init --recursive --depth 1)
  endif()
  if(GIT_TAG)
    # Reuse pinned checkouts offline. Never reset or delete a user's work.
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD "${GIT_TAG}^{commit}"
      WORKING_DIRECTORY "${src}" OUTPUT_VARIABLE refs RESULT_VARIABLE result
      OUTPUT_STRIP_TRAILING_WHITESPACE)
    string(REPLACE "\n" ";" refs "${refs}")
    list(REMOVE_DUPLICATES refs)
    list(LENGTH refs count)
    if(NOT result STREQUAL "0" OR NOT count EQUAL 1)
      message(FATAL_ERROR "${src} must be at ${GIT_TAG}. Move it aside and configure again.")
    endif()
  endif()
endfunction()

function(openkai_patch name filename)
  set(src "${OPENKAI_3RDPARTY}/${name}")
  set(patch "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/${filename}")
  execute_process(COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${patch}"
    WORKING_DIRECTORY "${src}" RESULT_VARIABLE unapplied ERROR_QUIET)
  if(unapplied)
    openkai_run("${src}" "${GIT_EXECUTABLE}" apply "${patch}")
  endif()
endfunction()

function(openkai_build name)
  cmake_parse_arguments(DEP "NO_INSTALL" "TARGET" "ARGS" ${ARGN})
  set(src "${OPENKAI_3RDPARTY}/${name}")
  set(build "${OPENKAI_3RDPARTY}/build/${name}")
  set(env "${CMAKE_COMMAND}" -E env --unset=ROS_VERSION
    "PKG_CONFIG_PATH=${OPENKAI_PREFIX}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}")
  if(CMAKE_VERSION VERSION_GREATER_EQUAL 4)
    # Older projects (including nested ExternalProject builds) predate CMake 4.
    list(APPEND env CMAKE_POLICY_VERSION_MINIMUM=3.5)
  endif()
  if(CMAKE_TOOLCHAIN_FILE)
    list(APPEND DEP_ARGS "-DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}")
  endif()
  set(configure "${CMAKE_COMMAND}" -S "${src}" -B "${build}"
    -DCMAKE_BUILD_TYPE=Release "-DCMAKE_INSTALL_PREFIX=${OPENKAI_PREFIX}"
    -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_INSTALL_MESSAGE=NEVER
    "-DCMAKE_INSTALL_RPATH=${OPENKAI_PREFIX}/lib" "-DCMAKE_PREFIX_PATH=${OPENKAI_PREFIX}"
    "-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}" "-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
    ${DEP_ARGS})
  # Let the upstream build system track changes to sources and CMake files.
  # Re-running configure unconditionally can trigger fresh network downloads.
  set(settings "${build}/openkai-configure.txt")
  if(EXISTS "${settings}" AND EXISTS "${build}/CMakeCache.txt")
    file(READ "${settings}" previous)
  endif()
  if(NOT "${previous}" STREQUAL "${configure}")
    message(STATUS "Configuring ${name} in ${build}")
    file(REMOVE "${settings}")
    openkai_run("${src}" ${env} ${configure})
  endif()
  # CMake can discard command-line options when a compiler change resets
  # the upstream cache. Never run installation with a system prefix.
  file(STRINGS "${build}/CMakeCache.txt" prefix REGEX "^CMAKE_INSTALL_PREFIX:")
  string(REGEX REPLACE "^[^=]*=" "" prefix "${prefix}")
  if(NOT prefix STREQUAL OPENKAI_PREFIX)
    message(FATAL_ERROR "${name} changed its install prefix. Reconfigure or move ${build} aside.")
  endif()
  if(NOT EXISTS "${settings}")
    file(WRITE "${settings}" "${configure}")
  endif()
  if(DEP_TARGET)
    set(target --target "${DEP_TARGET}")
  endif()
  openkai_run("${src}" ${env} "${CMAKE_COMMAND}" --build "${build}"
    --config Release --parallel "${OPENKAI_JOBS}" ${target})
  if(NOT DEP_NO_INSTALL)
    openkai_run("${src}" ${env} "${CMAKE_COMMAND}" --install "${build}" --config Release --prefix "${OPENKAI_PREFIX}")
  endif()
endfunction()

function(openkai_autotools name)
  find_program(AUTORECONF autoreconf REQUIRED)
  find_program(MAKE_EXECUTABLE make REQUIRED)
  set(src "${OPENKAI_3RDPARTY}/${name}")
  set(build "${OPENKAI_3RDPARTY}/build/${name}")
  file(MAKE_DIRECTORY "${build}")
  if(NOT EXISTS "${src}/configure")
    openkai_run("${src}" "${AUTORECONF}" --install --symlink)
  endif()
  if(NOT EXISTS "${build}/Makefile")
    openkai_run("${build}" "${CMAKE_COMMAND}" -E env "CC=${CMAKE_C_COMPILER}"
      "PKG_CONFIG_PATH=${OPENKAI_PREFIX}/lib/pkgconfig:$ENV{PKG_CONFIG_PATH}"
      "LDFLAGS=-Wl,-rpath,${OPENKAI_PREFIX}/lib $ENV{LDFLAGS}"
      "${src}/configure" "--prefix=${OPENKAI_PREFIX}")
  endif()
  openkai_run("${build}" "${MAKE_EXECUTABLE}" "-j${OPENKAI_JOBS}")
  if("CHECK" IN_LIST ARGN)
    openkai_run("${build}" "${MAKE_EXECUTABLE}" check)
  endif()
  openkai_run("${build}" "${MAKE_EXECUTABLE}" "prefix=${OPENKAI_PREFIX}" install)
endfunction()
