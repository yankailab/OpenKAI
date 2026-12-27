if(USE_DYNAMIXEL)
  openkai_clone(DynamixelSDK https://github.com/ROBOTIS-GIT/DynamixelSDK.git)
  # The standalone C++ project selects the target architecture without -m64.
  openkai_build(DynamixelSDK/c++ ARGS -DDYNAMIXEL_SDK_RUN_LDCONFIG=OFF)
  add_definitions(-DUSE_DYNAMIXEL)
  list(APPEND OpenKAI_include "${OPENKAI_PREFIX}/include" "${OPENKAI_PREFIX}/include/dynamixel_sdk")
  list(APPEND OpenKAI_lib "${OPENKAI_PREFIX}/lib/libdxl_cpp.so")
endif()

if(USE_XARM)
  openkai_clone(xArm-CPLUS-SDK https://github.com/xArm-Developer/xArm-CPLUS-SDK.git)
  openkai_build(xArm-CPLUS-SDK ARGS -DBUILD_SHARED_LIBS=ON)
  add_definitions(-DUSE_XARM)
  list(APPEND OpenKAI_include "${OPENKAI_PREFIX}/include")
  list(APPEND OpenKAI_lib "${OPENKAI_PREFIX}/lib/libxarm.so")
endif()

if(USE_JETSON_INFERENCE)
  openkai_clone(jetson-inference https://github.com/dusty-nv/jetson-inference.git RECURSIVE)
  # Skip upstream's interactive apt/pip installer and system-wide ldconfig.
  openkai_build(jetson-inference NO_INSTALL TARGET jetson-inference ARGS
    -DBUILD_DEPS=OFF -DBUILD_INTERACTIVE=OFF
    "-DCMAKE_PROJECT_INCLUDE=${CMAKE_CURRENT_LIST_DIR}/JetsonInferenceSettings.cmake")
  set(jetson_output "${OPENKAI_3RDPARTY}/build/jetson-inference/${CMAKE_SYSTEM_PROCESSOR}")
  add_definitions(-DUSE_JETSON_INFERENCE)
  list(APPEND OpenKAI_install_rpath "${jetson_output}/lib")
  list(APPEND OpenKAI_include "${jetson_output}/include" "${jetson_output}/include/jetson-inference")
  list(APPEND OpenKAI_lib "${jetson_output}/lib/libjetson-inference.so" "${jetson_output}/lib/libjetson-utils.so")
endif()
