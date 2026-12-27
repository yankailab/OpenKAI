# The CPU SLAM stack uses one Eigen installation and the unstable GTSAM library.
if(CMAKE_VERSION VERSION_LESS 3.22)
  message(FATAL_ERROR "USE_GLIM requires CMake 3.22 or newer for gtsam_points")
endif()

openkai_clone(gtsam https://github.com/borglab/gtsam.git TAG 4.3a1)
# Supply the missing assert header and compute the Frobenius Jacobians when
# either output is requested.
openkai_patch(gtsam gtsam-4.3a1.patch)
openkai_build(gtsam ARGS
  -DGTSAM_BUILD_TESTS=OFF
  -DGTSAM_BUILD_EXAMPLES_ALWAYS=OFF
  -DGTSAM_BUILD_TIMING_ALWAYS=OFF
  -DGTSAM_BUILD_UNSTABLE=ON
  -DGTSAM_BUILD_PYTHON=OFF
  -DGTSAM_INSTALL_MATLAB_TOOLBOX=OFF
  -DGTSAM_WITH_TBB=OFF
  -DGTSAM_USE_SYSTEM_EIGEN=ON
  "-DEigen3_DIR=${Eigen3_DIR}"
  -DGTSAM_BUILD_WITH_MARCH_NATIVE=OFF)

# Override cached system package paths when upgrading an existing OpenKAI build.
set(GTSAM_DIR "${OPENKAI_PREFIX}/lib/cmake/GTSAM")
set(GTSAM_UNSTABLE_DIR "${OPENKAI_PREFIX}/lib/cmake/GTSAM_UNSTABLE")
openkai_clone(gtsam_points https://github.com/koide3/gtsam_points.git TAG v1.2.2)
openkai_build(gtsam_points ARGS
  "-DEigen3_DIR=${Eigen3_DIR}"
  -DBUILD_WITH_CUDA=OFF
  -DBUILD_WITH_TBB=OFF
  -DBUILD_WITH_OPENMP=ON
  -DBUILD_WITH_MARCH_NATIVE=OFF
  -DBUILD_DEMO=OFF
  -DBUILD_EXAMPLE=OFF
  -DBUILD_TOOLS=OFF
  -DBUILD_TESTS=OFF
  -DBUILD_TESTS_PCL=OFF)

set(gtsam_points_DIR "${OPENKAI_PREFIX}/lib/cmake/gtsam_points")
openkai_clone(glim https://github.com/koide3/glim.git TAG v1.2.2)
openkai_build(glim ARGS
  "-DEigen3_DIR=${Eigen3_DIR}"
  -DBUILD_WITH_CUDA=OFF
  -DBUILD_WITH_VIEWER=OFF
  -DBUILD_WITH_OPENCV=OFF
  -DBUILD_WITH_MARCH_NATIVE=OFF)
