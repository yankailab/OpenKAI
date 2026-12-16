cmake_minimum_required(VERSION 3.18)
project(OpenKAI VERSION 0.0.1)
set(CMAKE_BUILD_TYPE "Debug" CACHE STRING "")

option(BUILD_EXECUTABLE "Build the OpenKAI executable alongside the shared library" OFF)
option(BUILD_SAMPLES "Build all sample programs" OFF)

option(USE_CUDA "Use NVIDIA CUDA" OFF)
option(USE_DYNAMIXEL "Use Dynamixel" OFF)
option(USE_FTSERVO "Use the external FTServo_Linux servo library" OFF)
option(USE_IMGUI "Use Dear ImGui 3D viewer" OFF)
option(USE_GLIM "Use GLIM SLAM" OFF)
option(USE_GLOG "Use glog" ON)
option(USE_JETSON_INFERENCE "Use Jetson Inference" OFF)
option(USE_LIBMODBUS "Use libmodbus" OFF)
option(USE_MAVLINK "Use MAVLink" OFF)
option(USE_MUJOCO "Link the local MuJoCo build with Filament rendering" OFF)
option(USE_OPEN3D "Use Open3D" OFF)
option(USE_OPENCL "Use OpenCL" OFF)
option(USE_OPENCV "Use OpenCV" OFF)
option(USE_OPENCV_CONTRIB "Use OpenCV contribution" OFF)
option(USE_ONNXRUNTIME "Use ONNX Runtime" OFF)
option(USE_ORBBEC "Use Orbbec" OFF)
option(USE_REALSENSE "Use Intel RealSense" OFF)
option(USE_SCEPTER_SDK "Use Scepter SDK" OFF)
option(USE_SPOR_SENSOR_SDK "Use Spor laser line scanner SDK" OFF)
option(USE_WSSERVER "Build WebSocket IO modules" OFF)
option(USE_XDYNAMICS "Use XDynamics SDK" OFF)
option(USE_XARM "Use xArm" OFF)

option(WITH_ALL_MODULES "" OFF)

option(WITH_ACTUATOR "" OFF)
option(WITH_AUTOPILOT "" OFF)
option(WITH_ARDUPILOT "" OFF)
option(WITH_COMPUTE "" OFF)
option(WITH_CONTROL "" OFF)
option(WITH_FILE "" OFF)
option(WITH_DETECTOR "" OFF)
option(WITH_FILTER "" OFF)
option(WITH_IO "" OFF)
option(WITH_NAVIGATION "" OFF)
option(WITH_NET "" OFF)
option(WITH_PROTOCOL "" OFF)
option(WITH_SOLVER "" OFF)
option(WITH_SENSOR "" OFF)
option(WITH_SLAM "" OFF)
option(WITH_SWARM "" OFF)
option(WITH_TOOLS "Build calibration tools" OFF)
option(WITH_UI "" OFF)
option(WITH_UNIVERSE "" OFF)
option(WITH_VISION "" OFF)

# Eigen 5 retains the Eigen3 package name and Eigen3::Eigen target.
find_package(Eigen3 5 REQUIRED CONFIG)
message(STATUS "Found Eigen ${Eigen3_VERSION}: ${Eigen3_DIR}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Common warnings
add_compile_options(
    -Wall
    -fmessage-length=0
    -MMD
    -MP
)

# Optimization follows CMAKE_BUILD_TYPE and CMAKE_<LANG>_FLAGS_<CONFIG>.
option(ENABLE_NATIVE_ARCH "Optimize for the build machine's CPU" OFF)
if(ENABLE_NATIVE_ARCH)
    add_compile_options(-march=native)
endif()

set(OpenKAI_definitions "")
set(OpenKAI_libDir /usr/lib /usr/local/lib)
set(OpenKAI_include /usr/local/include /usr/include)
set(OpenKAI_lib pthread uuid Eigen3::Eigen gsl gslcblas m ncurses ssl crypto rt uvc usb-1.0)

# Common
file(GLOB_RECURSE OpenKAI_cpp src/Base/*.cpp src/Base/*.cc src/Base/*.c)

file(GLOB_RECURSE Arithmetic_cpp src/Arithmetic/*.cpp src/Arithmetic/*.cc src/Arithmetic/*.c)
list(APPEND OpenKAI_cpp ${Arithmetic_cpp})

file(GLOB_RECURSE Instance_cpp src/Instance/*.cpp src/Instance/*.cc src/Instance/*.c)
list(APPEND OpenKAI_cpp	${Instance_cpp})

file(GLOB_RECURSE IPC_cpp src/IPC/*.cpp src/IPC/*.cc src/IPC/*.c)
list(APPEND OpenKAI_cpp	${IPC_cpp})

file(GLOB_RECURSE Primitive_cpp src/Primitive/*.cpp src/Primitive/*.cc src/Primitive/*.c)
list(APPEND OpenKAI_cpp
	${Primitive_cpp}
	src/UI/_Console.cpp
	src/File/_FileBase.cpp
)

list(APPEND OpenKAI_cpp
  src/Universe/_TransformRigid.cpp
  src/DataObject/BBoxStream.cpp
  src/DataObject/BytePacketStream.cpp
  src/DataObject/CANframeStream.cpp
  src/DataObject/RadarObjStream.cpp
  src/DataObject/DataObjBase.cpp
  src/DataObject/DataObjStream.cpp
  src/DataObject/IMUstream.cpp
  src/DataObject/LineFrame.cpp
  src/DataObject/PCLframe.cpp
  src/DataObject/PCLstream.cpp
  src/DataObject/PCLmap.cpp
  src/DataObject/SharedMemoryFrame.cpp
  src/DataObject/UGLIDcellStream.cpp
)

if(USE_MAVLINK)
  list(APPEND OpenKAI_cpp
  src/DataObject/MavlinkStream.cpp
  src/DataObject/Mavlink/MavMsgBase.cpp
  src/DataObject/Mavlink/MavAttitude.cpp
  src/DataObject/Mavlink/MavAttitudeQuaternion.cpp
  src/DataObject/Mavlink/MavBatteryStatus.cpp
  src/DataObject/Mavlink/MavButtonChange.cpp
  src/DataObject/Mavlink/MavCommandAck.cpp
  src/DataObject/Mavlink/MavCommandInt.cpp
  src/DataObject/Mavlink/MavCommandLong.cpp
  src/DataObject/Mavlink/MavDistanceSensor.cpp
  src/DataObject/Mavlink/MavGlobalPositionINT.cpp
  src/DataObject/Mavlink/MavGlobalVisionPositionEstimate.cpp
  src/DataObject/Mavlink/MavGpsInput.cpp
  src/DataObject/Mavlink/MavGpsRawINT.cpp
  src/DataObject/Mavlink/MavGpsRTCMdata.cpp
  src/DataObject/Mavlink/MavHeartbeat.cpp
  src/DataObject/Mavlink/MavHighresIMU.cpp
  src/DataObject/Mavlink/MavHomePosition.cpp
  src/DataObject/Mavlink/MavLandingTarget.cpp
  src/DataObject/Mavlink/MavLocalPositionNED.cpp
  src/DataObject/Mavlink/MavMissionCount.cpp
  src/DataObject/Mavlink/MavMissionCurrent.cpp
  src/DataObject/Mavlink/MavMissionRequestList.cpp
  src/DataObject/Mavlink/MavMissionRequestInt.cpp
  src/DataObject/Mavlink/MavMissionItemInt.cpp
  src/DataObject/Mavlink/MavMissionAck.cpp
  src/DataObject/Mavlink/MavMissionSetCurrent.cpp
  src/DataObject/Mavlink/MavMissionClearAll.cpp
  src/DataObject/Mavlink/MavMissionItemReached.cpp
  src/DataObject/Mavlink/MavMountConfigure.cpp
  src/DataObject/Mavlink/MavMountControl.cpp
  src/DataObject/Mavlink/MavMountStatus.cpp
  src/DataObject/Mavlink/MavParamRequestRead.cpp
  src/DataObject/Mavlink/MavParamSet.cpp
  src/DataObject/Mavlink/MavParamValue.cpp
  src/DataObject/Mavlink/MavPositionTargetLocalNED.cpp
  src/DataObject/Mavlink/MavPositionTargetGlobalINT.cpp
  src/DataObject/Mavlink/MavRadioStatus.cpp
  src/DataObject/Mavlink/MavRawIMU.cpp
  src/DataObject/Mavlink/MavRcChannels.cpp
  src/DataObject/Mavlink/MavRcChannelsOverride.cpp
  src/DataObject/Mavlink/MavRequestDataStream.cpp
  src/DataObject/Mavlink/MavServoOutputRaw.cpp
  src/DataObject/Mavlink/MavSetAttitudeTarget.cpp
  src/DataObject/Mavlink/MavSetMode.cpp
  src/DataObject/Mavlink/MavSetPositionTargetLocalNED.cpp
  src/DataObject/Mavlink/MavSetPositionTargetGlobalINT.cpp
  src/DataObject/Mavlink/MavStatusText.cpp
  src/DataObject/Mavlink/MavSysStatus.cpp
  src/DataObject/Mavlink/MavScaledIMU.cpp
  src/DataObject/Mavlink/MavVisionPositionEstimate.cpp
  src/DataObject/Mavlink/MavVisionSpeedEstimate.cpp
  )
endif()

if(USE_OPENCV)
list(APPEND OpenKAI_cpp
  src/DataObject/RGBframe.cpp
  src/DataObject/RGBDframe.cpp
)
endif()

# All modules
if(WITH_ALL_MODULES)
  set(USE_OPENCV ON CACHE BOOL "" FORCE)
  set(USE_OPENCV_CONTRIB ON CACHE BOOL "" FORCE)
  set(WITH_ACTUATOR ON CACHE BOOL "" FORCE)
  set(WITH_AUTOPILOT ON CACHE BOOL "" FORCE)
  set(WITH_ARDUPILOT ON CACHE BOOL "" FORCE)
  set(WITH_CONTROL ON CACHE BOOL "" FORCE)
  set(WITH_DETECTOR ON CACHE BOOL "" FORCE)
  set(WITH_FILE ON CACHE BOOL "" FORCE)
  set(WITH_FILTER ON CACHE BOOL "" FORCE)
  set(WITH_IO ON CACHE BOOL "" FORCE)
  set(WITH_NAVIGATION ON CACHE BOOL "" FORCE)
  set(WITH_NET ON CACHE BOOL "" FORCE)
  set(WITH_PROTOCOL ON CACHE BOOL "" FORCE)
  set(WITH_SENSOR ON CACHE BOOL "" FORCE)
  set(WITH_SLAM ON CACHE BOOL "" FORCE)
  set(WITH_SOLVER ON CACHE BOOL "" FORCE)
  set(WITH_SWARM ON CACHE BOOL "" FORCE)
  set(WITH_UI ON CACHE BOOL "" FORCE)
  set(WITH_UNIVERSE ON CACHE BOOL "" FORCE)
  set(WITH_VISION ON CACHE BOOL "" FORCE)
endif()

# Boost networking is shared by WebSocket IO, HTTP servers and web viewers.
if(WITH_NET OR WITH_UNIVERSE OR (WITH_IO AND USE_WSSERVER))
  find_package(Boost 1.70 CONFIG REQUIRED)
  add_definitions(-DBOOST_ERROR_CODE_HEADER_ONLY)
  list(APPEND OpenKAI_include ${Boost_INCLUDE_DIRS})
endif()
if(WITH_NET OR WITH_UNIVERSE)
  list(APPEND OpenKAI_cpp src/Net/HttpServer.cpp)
endif()

# Optional modules
if(USE_FTSERVO)
  set(WITH_ACTUATOR ON)
endif()

if(WITH_UNIVERSE)
  add_definitions(-DWITH_UNIVERSE)
  list(APPEND OpenKAI_cpp
	src/IO/WebSocketStream.cpp
	src/UI/Viewer/Web/_WebSelectableOctGrid.cpp
	src/UI/Viewer/SelectableOctGridSources.cpp
	src/UI/Viewer/Web/_WebGeometry.cpp
  src/Universe/Grid/_OctreeGridBase.cpp
	src/Universe/Grid/_OctreeGridPCL.cpp
	src/Universe/Grid/_SelectableOctGridPCL.cpp
	src/Universe/Geometry/PointCloud/_PCLfile.cpp
	src/Universe/Geometry/PointCloud/Pipeline/_PCmerge.cpp
	src/Universe/Geometry/PointCloud/Pipeline/_PCsend.cpp
	src/Universe/Geometry/PointCloud/Pipeline/_PCrecv.cpp
	src/Universe/Geometry/_GeometryViewerBase.cpp
  )

  if(USE_MAVLINK)
    list(APPEND OpenKAI_cpp
      src/UI/Viewer/Web/_WebMavlinkStream.cpp
      src/UI/Viewer/Web/WebMavlinkProtocol.cpp
    )
  endif()

  if(WITH_UI)
    if(USE_IMGUI)
      list(APPEND OpenKAI_cpp
			src/UI/Viewer/ImGUI/_ImGUIselectableOctGrid.cpp
			src/UI/Viewer/ImGUI/ImGUIglRenderer.cpp
			src/UI/Viewer/ImGUI/ImGUIbackend.cpp
      )
    endif() # imgui
  endif() # ui

  if(USE_OPEN3D)
    list(APPEND OpenKAI_cpp
		src/Universe/Geometry/PointCloud/Pipeline/_PCcrop.cpp
		src/Universe/Geometry/PointCloud/Pipeline/_PCremove.cpp
		src/Universe/Geometry/PointCloud/Pipeline/_PCdownSample.cpp
		src/Universe/Geometry/PointCloud/Registration/_PCregistCol.cpp
		src/Universe/Geometry/PointCloud/Registration/_PCregistICP.cpp
		src/Universe/Geometry/PointCloud/Registration/_PCregistGlobal.cpp
      )
  endif()
endif()

if(WITH_ACTUATOR)
  add_definitions(-DWITH_ACTUATOR)
  list(APPEND OpenKAI_cpp
	src/Actuator/_ActuatorBase.cpp
	src/Actuator/Motor/_DDSM.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp
		src/Actuator/_IAI.cpp
		src/Actuator/_OrientalMotor.cpp
		src/Actuator/_HYMCU_RS485.cpp
		src/Actuator/Motor/_ZLAC8015.cpp
		src/Actuator/Motor/_ZLAC8015D.cpp
		src/Actuator/Motor/_ZDmotor.cpp
    )
  endif()
  if(USE_FTSERVO)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
      message(FATAL_ERROR "USE_FTSERVO requires Linux (FTServo_Linux serial transport)")
    endif()
    set(FTSERVO_ROOT "FTServo_Linux" CACHE PATH
      "Path to the FTServo_Linux source checkout")
    get_filename_component(FTSERVO_ROOT "${FTSERVO_ROOT}" ABSOLUTE
      BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    # Compile the upstream sources as part of OpenKAI; no separate SDK build.
    file(GLOB FTServo_sources CONFIGURE_DEPENDS
      "${FTSERVO_ROOT}/src/*.cpp" "${FTSERVO_ROOT}/src/*.h")
    add_definitions(-DUSE_FTSERVO)
    list(APPEND OpenKAI_include "${FTSERVO_ROOT}/src")
    list(APPEND OpenKAI_cpp src/Actuator/_FTservo.cpp ${FTServo_sources})
  endif()
  if(USE_XARM)
    list(APPEND OpenKAI_cpp
		src/Actuator/Articulated/_xArm.cpp
    )
  endif()
endif()

if(WITH_AUTOPILOT)
  add_definitions(-DWITH_AUTOPILOT)
  file(GLOB_RECURSE Autopilot_cpp src/Autopilot/*.cpp src/Autopilot/*.cc src/Autopilot/*.c)
  # ArduPilot sources are selected with their dependencies below.
  list(FILTER Autopilot_cpp EXCLUDE REGEX "/FC/ArduPilot/")
  list(APPEND OpenKAI_cpp
	${Autopilot_cpp}
	src/Autopilot/Ground/_ApDrive.cpp
  )

endif()

if(WITH_ARDUPILOT AND USE_MAVLINK)
  add_definitions(-DWITH_ARDUPILOT)
  list(APPEND OpenKAI_cpp
  	src/Autopilot/FC/ArduPilot/_APmav_base.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_copter.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_rover.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_mission.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_move.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_rcChannel.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_relay.cpp
  	src/Autopilot/FC/ArduPilot/_APmav_servo.cpp
  )
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/_APmav_depthVision.cpp
    )
    if(USE_OPENCV_CONTRIB)
      list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/_APmav_follow.cpp
		src/Autopilot/FC/ArduPilot/_APmav_land.cpp
      )
    endif() #opencv_contrib
  endif() #opencv
  if(WITH_NAVIGATION)
    list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/_APmav_RTCM.cpp
		src/Autopilot/FC/ArduPilot/_APmav_visionEstimate.cpp
    )
  endif()
  if(WITH_SWARM)
  endif()
endif()

if(WITH_COMPUTE)
  add_definitions(-DWITH_COMPUTE)
  if(USE_OPENCL)
    file(GLOB_RECURSE OCL_cpp src/Compute/OpenCL/*.cpp)
    list(APPEND OpenKAI_cpp
		${OCL_cpp}
    )
  endif()
endif()

if(WITH_CONTROL)
  add_definitions(-DWITH_CONTROL)
  file(GLOB_RECURSE Control_cpp src/Control/*.cpp src/Control/*.cc src/Control/*.c)
  list(APPEND OpenKAI_cpp
	${Control_cpp}
  )
endif()

if(WITH_DETECTOR)
  add_definitions(-DWITH_DETECTOR)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
  		src/Detector/_DetectorBase.cpp
  		src/Detector/_Contour.cpp
    )
    if(USE_ONNXRUNTIME)
      list(APPEND OpenKAI_cpp
		    src/Detector/_YOLO26detectONNX.cpp
		    src/Detector/_YOLO26depthEstONNX.cpp
      )
    endif()

    if(USE_OPENCV_CONTRIB)
      list(APPEND OpenKAI_cpp
    		src/Detector/_ArUco.cpp
	    	src/Tracker/_TrackerBase.cpp
	    	src/Tracker/_SingleTracker.cpp
      )
    endif()
  endif()
endif()

if(WITH_FILE)
  add_definitions(-DWITH_FILE)
endif()

if(WITH_FILTER)
  add_definitions(-DWITH_FILTER)
  file(GLOB_RECURSE Filter_cpp src/Filter/*.cpp src/Filter/*.cc src/Filter/*.c)
  list(APPEND OpenKAI_cpp
	${Filter_cpp}
  )
endif()

if(WITH_IO)
  add_definitions(-DWITH_IO)
  list(APPEND OpenKAI_cpp
	src/IO/_ADIObase.cpp
	src/IO/_IObase.cpp
	src/IO/_SerialPort.cpp
	src/IO/_TCPclient.cpp
	src/IO/_TCPserver.cpp
	src/IO/_UDP.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp src/IO/_ADIO_EBYTE.cpp)
  endif()
  if(USE_WSSERVER)
    add_definitions(-DUSE_WSSERVER)
    list(APPEND OpenKAI_cpp
		src/IO/_WebSocket.cpp
		src/IO/_WebSocketServer.cpp
    )
  endif()
endif()

if(WITH_NAVIGATION)
  add_definitions(-DWITH_NAVIGATION)
  file(GLOB_RECURSE Dependencies_nav src/Dependencies/minmea.c)
  list(APPEND OpenKAI_cpp
	${Dependencies_nav}
	src/Navigation/_NavBase.cpp
	src/Navigation/_GPS.cpp
	src/Navigation/_RTCMcast.cpp
	src/Navigation/_GeoFence.cpp
  )
endif()

if(WITH_SLAM)
  add_definitions(-DWITH_SLAM)
  list(APPEND OpenKAI_cpp
	src/SLAM/_SLAMbase.cpp
  )
  if(NOT WITH_NAVIGATION)
    list(APPEND OpenKAI_cpp
		src/Navigation/_NavBase.cpp
    )
  endif()
  if(NOT WITH_PROTOCOL)
    list(APPEND OpenKAI_cpp
		src/Protocol/_ProtocolBase.cpp
		src/Protocol/_JSONbase.cpp
    )
  endif()
  if(NOT WITH_IO)
    list(APPEND OpenKAI_cpp
		src/IO/_IObase.cpp
    )
  endif()
  if(NOT WITH_UNIVERSE)
    list(APPEND OpenKAI_cpp
		src/Universe/Geometry/PointCloud/_PCLfile.cpp
    )
  endif()
  if(USE_GLIM)
    list(APPEND OpenKAI_cpp
		src/SLAM/_GLIM.cpp
    )
    # WITH_UNIVERSE supplies the common HTTP server and camera configuration.
    if(WITH_UNIVERSE)
      list(APPEND OpenKAI_cpp
		src/UI/Viewer/Web/_WebGLIM.cpp
      )
    endif()
  endif()
endif()

if(WITH_NET)
  add_definitions(-DWITH_NET)
  list(APPEND OpenKAI_cpp
	src/Net/_HttpServer.cpp
	src/Net/base64.cpp
	src/Net/_Uploader.cpp
	src/Net/HttpClient.cpp
  )
  set(OpenKAI_lib ${OpenKAI_lib} event event_core)
endif()

if(WITH_PROTOCOL)
  add_definitions(-DWITH_PROTOCOL)
  file(GLOB_RECURSE Protocol_cpp CONFIGURE_DEPENDS src/Protocol/*.cpp src/Protocol/*.cc src/Protocol/*.c)
  # The Modbus wrapper is added with its dependency below.
  list(REMOVE_ITEM Protocol_cpp "${CMAKE_CURRENT_SOURCE_DIR}/src/Protocol/_Modbus.cpp")
  if(NOT USE_MAVLINK)
    list(REMOVE_ITEM Protocol_cpp "${CMAKE_CURRENT_SOURCE_DIR}/src/Protocol/_Mavlink.cpp")
  endif()
  list(APPEND OpenKAI_cpp
	${Protocol_cpp}
  )
endif()

if(WITH_SOLVER)
  add_definitions(-DWITH_SOLVER)
  list(APPEND OpenKAI_cpp
	src/Solver/_SATbase.cpp
	src/Solver/_IsingBase.cpp
  )
endif()

# RealSense's embedded IMU preview also uses the shared orientation filter.
if(WITH_SENSOR OR USE_REALSENSE)
  file(GLOB_RECURSE Dependencies_sensor src/Dependencies/SensorFusion/*.cpp src/Dependencies/SensorFusion/*.c)
  list(APPEND OpenKAI_cpp ${Dependencies_sensor})
endif()

if(WITH_SENSOR)
  add_definitions(-DWITH_SENSOR)
  list(APPEND OpenKAI_cpp
	src/Sensor/Distance/_TOFsense.cpp
	src/Sensor/Radar/Nanoradar/_AFM711.cpp
	src/Sensor/Distance/_BenewakeTF.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp src/Sensor/Distance/_LeddarVu.cpp)
  endif()
  if(USE_SPOR_SENSOR_SDK)
    list(APPEND OpenKAI_cpp src/Sensor/LineScanner/_SporSensor.cpp)
  endif()
  if(WITH_UNIVERSE)
    list(APPEND OpenKAI_cpp
		src/Sensor/LiDAR/Livox/Livox1/_Livox1.cpp
		src/Sensor/LiDAR/Livox/Livox2/_Livox2.cpp
		src/Sensor/LiDAR/RoboSense/E1R/_E1R.cpp
		src/Sensor/LiDAR/RoboSense/Airy/_Airy.cpp
    )
  endif() # 3D
endif() # sensor

if(WITH_SWARM)
  add_definitions(-DWITH_SWARM)
  file(GLOB_RECURSE Swarm_cpp src/Swarm/*.cpp src/Swarm/*.cc src/Swarm/*.c)
  list(APPEND OpenKAI_cpp
	${Swarm_cpp}
  )
endif()

if(WITH_TOOLS)
  add_definitions(-DWITH_TOOLS)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
		src/Tools/_CamCalib.cpp
    )
    if(WITH_UNIVERSE AND USE_OPEN3D)
      list(APPEND OpenKAI_cpp
		src/Tools/_LCalign.cpp
      )
    endif()
  endif()
endif()

if(WITH_UI)
  add_definitions(-DWITH_UI)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
		src/UI/_OCVwindow.cpp
    )
  endif()
endif()

if(WITH_VISION)
  add_definitions(-DWITH_VISION)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
	  src/Vision/_RGBbase.cpp
	  src/Vision/RGBD/_RGBDbase.cpp
		src/Vision/_Camera.cpp
		src/Vision/_HiKthermal.cpp
		src/Vision/_VideoFile.cpp
		src/Vision/_ImgFile.cpp
		src/Vision/_GStreamer.cpp
		src/Vision/Pipeline/_D2RGB.cpp
		src/Vision/Pipeline/_Contrast.cpp
		src/Vision/Pipeline/_ColorConvert.cpp
		src/Vision/Pipeline/_Crop.cpp
		src/Vision/Pipeline/_Erode.cpp
		src/Vision/Pipeline/_HistEqualize.cpp
		src/Vision/Pipeline/_Invert.cpp
		src/Vision/Pipeline/_InRange.cpp
		src/Vision/Pipeline/_Morphology.cpp
		src/Vision/Pipeline/_Mask.cpp
		src/Vision/Pipeline/_Resize.cpp
		src/Vision/Pipeline/_Remap.cpp
		src/Vision/Pipeline/_Rotate.cpp
		src/Vision/Pipeline/_Threshold.cpp
		src/Vision/Pipeline/_Thermal2RGB.cpp
    )
    if(USE_ORBBEC)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/_Orbbec.cpp)
    endif()
    if(USE_REALSENSE)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/_RealSense.cpp)
     endif()
    if(USE_SCEPTER_SDK)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/_Scepter.cpp)
     endif()
    if(USE_XDYNAMICS)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/_XDynamics.cpp)
   endif()
  endif() # opencv
endif()

# Dependencies

if(USE_CUDA)
  add_definitions(-DUSE_CUDA)
  set(CUDA_include "/usr/local/cuda/include" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${CUDA_include})
  set(CUDA_ARCH "72" CACHE STRING "")
endif()

if(USE_DYNAMIXEL)
  add_definitions(-DUSE_DYNAMIXEL)
  set(OpenKAI_lib ${OpenKAI_lib} dxl_x64_cpp)
endif()

if(USE_GLOG)
  add_definitions(-DUSE_GLOG)
  set(OpenKAI_lib ${OpenKAI_lib} glog)
endif()

if(WITH_SLAM AND USE_GLIM)
  find_package(glim REQUIRED CONFIG)
  add_definitions(-DUSE_GLIM)
  list(APPEND OpenKAI_lib glim::glim)
  if(USE_SCEPTER_SDK AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # Scepter embeds a different spdlog/fmt ABI. Its own references bind locally
    # (DT_SYMBOLIC), but its exported symbols must not interpose on GLIM's logger.
    # Retain GLIM's spdlog before Scepter in DT_NEEDED even when OpenKAI itself
    # has no direct spdlog calls and the linker enables --as-needed by default.
    list(APPEND OpenKAI_lib
      "-Wl,--push-state,--no-as-needed" spdlog::spdlog "-Wl,--pop-state")
  endif()
  # Standalone GLIM installs headers under include/glim, while some releases
  # export include/glim as their include root with an additional nested directory.
  get_target_property(OpenKAI_GLIM_INCLUDE_HINTS glim::glim INTERFACE_INCLUDE_DIRECTORIES)
  find_path(OpenKAI_GLIM_INCLUDE_DIR glim/odometry/odometry_estimation_base.hpp
    HINTS ${OpenKAI_GLIM_INCLUDE_HINTS} ${glim_INCLUDE_DIRS}
    PATH_SUFFIXES ..
    REQUIRED)
  list(APPEND OpenKAI_include ${OpenKAI_GLIM_INCLUDE_DIR})
endif()

if(USE_IMGUI)
  add_definitions(-DUSE_IMGUI)
  set(IMGUI_BACKEND "GLFW" CACHE STRING "Dear ImGui platform backend: GLFW or SDL2")
  set_property(CACHE IMGUI_BACKEND PROPERTY STRINGS GLFW SDL2)
  set(IMGUI_RENDERER "OPENGL" CACHE STRING "Dear ImGui renderer backend: OPENGL or OPENGLES")
  set_property(CACHE IMGUI_RENDERER PROPERTY STRINGS OPENGL OPENGLES)
  set(IMGUI_DIR "imgui" CACHE PATH "Dear ImGui source root containing imgui.cpp and backends/")

  string(TOUPPER "${IMGUI_BACKEND}" IMGUI_BACKEND_UPPER)
  string(TOUPPER "${IMGUI_RENDERER}" IMGUI_RENDERER_UPPER)

  if(NOT IMGUI_BACKEND_UPPER STREQUAL "GLFW" AND NOT IMGUI_BACKEND_UPPER STREQUAL "SDL2")
    message(FATAL_ERROR "IMGUI_BACKEND must be GLFW or SDL2")
  endif()

  if(NOT IMGUI_RENDERER_UPPER STREQUAL "OPENGL" AND NOT IMGUI_RENDERER_UPPER STREQUAL "OPENGLES")
    message(FATAL_ERROR "IMGUI_RENDERER must be OPENGL or OPENGLES")
  endif()

  set(IMGUI_INCLUDE_DIR ${IMGUI_DIR})
  set(IMGUI_BACKENDS_DIR ${IMGUI_DIR}/backends)
  list(APPEND OpenKAI_cpp
	${IMGUI_DIR}/imgui.cpp
	${IMGUI_DIR}/imgui_draw.cpp
	${IMGUI_DIR}/imgui_tables.cpp
	${IMGUI_DIR}/imgui_widgets.cpp
  )

  if(NOT IMGUI_INCLUDE_DIR)
    message(FATAL_ERROR "USE_IMGUI requires IMGUI_DIR or IMGUI_INCLUDE_DIR")
  endif()
  if(NOT IMGUI_BACKENDS_DIR)
    message(FATAL_ERROR "USE_IMGUI requires IMGUI_DIR or IMGUI_BACKENDS_DIR")
  endif()

  set(OpenKAI_include ${OpenKAI_include} ${IMGUI_INCLUDE_DIR} ${IMGUI_BACKENDS_DIR})

  if(IMGUI_BACKEND_UPPER STREQUAL "GLFW")
    add_definitions(-DOKAI_IMGUI_BACKEND_GLFW)
    if(EXISTS "${IMGUI_BACKENDS_DIR}/imgui_impl_glfw.cpp")
      list(APPEND OpenKAI_cpp
		${IMGUI_BACKENDS_DIR}/imgui_impl_glfw.cpp
      )
    endif()
    find_package(glfw3 QUIET)
    if(glfw3_FOUND)
      set(OpenKAI_lib ${OpenKAI_lib} glfw)
    else()
      set(OpenKAI_lib ${OpenKAI_lib} glfw)
    endif()
  elseif(IMGUI_BACKEND_UPPER STREQUAL "SDL2")
    add_definitions(-DOKAI_IMGUI_BACKEND_SDL)
    if(EXISTS "${IMGUI_BACKENDS_DIR}/imgui_impl_sdl2.cpp")
      list(APPEND OpenKAI_cpp
		${IMGUI_BACKENDS_DIR}/imgui_impl_sdl2.cpp
      )
    endif()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED sdl2)
    set(OpenKAI_include ${OpenKAI_include} ${SDL2_INCLUDE_DIRS})
    set(OpenKAI_libDir ${OpenKAI_libDir} ${SDL2_LIBRARY_DIRS})
    set(OpenKAI_lib ${OpenKAI_lib} ${SDL2_LIBRARIES})
  endif()

  if(IMGUI_RENDERER_UPPER STREQUAL "OPENGL")
    add_definitions(-DOKAI_IMGUI_RENDERER_OPENGL)
    if(EXISTS "${IMGUI_BACKENDS_DIR}/imgui_impl_opengl3.cpp")
      list(APPEND OpenKAI_cpp
		${IMGUI_BACKENDS_DIR}/imgui_impl_opengl3.cpp
      )
    endif()
    find_package(OpenGL REQUIRED)
    find_package(GLEW QUIET)
    if(GLEW_FOUND)
      set(OpenKAI_include ${OpenKAI_include} ${GLEW_INCLUDE_DIRS})
      set(OpenKAI_lib ${OpenKAI_lib} GLEW::GLEW)
    else()
      set(OpenKAI_lib ${OpenKAI_lib} GLEW)
    endif()
    set(OpenKAI_lib ${OpenKAI_lib} OpenGL::GL)
  elseif(IMGUI_RENDERER_UPPER STREQUAL "OPENGLES")
    add_definitions(-DOKAI_IMGUI_RENDERER_OPENGLES)
    if(EXISTS "${IMGUI_BACKENDS_DIR}/imgui_impl_opengl3.cpp")
      list(APPEND OpenKAI_cpp
		${IMGUI_BACKENDS_DIR}/imgui_impl_opengl3.cpp
      )
    endif()
    find_library(OPENGLES_LIB GLESv2)
    if(NOT OPENGLES_LIB)
      find_library(OPENGLES_LIB GLESv3)
    endif()
    if(NOT OPENGLES_LIB)
      message(FATAL_ERROR "IMGUI_RENDERER=OPENGLES requires GLESv2 or GLESv3")
    endif()
    set(OpenKAI_lib ${OpenKAI_lib} ${OPENGLES_LIB})
  endif()
endif()

if(USE_JETSON_INFERENCE)
  add_definitions(-DUSE_JETSON_INFERENCE)
  set(OpenKAI_include ${OpenKAI_include} "/usr/local/include/jetson-inference")
  set(OpenKAI_lib ${OpenKAI_lib} jetson-inference)
endif()

if(USE_M4RI)
  add_definitions(-DUSE_M4RI)
  set(OpenKAI_lib ${OpenKAI_lib} m4ri)
endif()


if(USE_MAVLINK)
  add_definitions(-DUSE_MAVLINK)
  set(MAVLINK_DIR "c_library_v2" CACHE PATH "MAVLink c_library_v2 root containing ardupilotmega/mavlink.h")
  list(APPEND OpenKAI_include "${MAVLINK_DIR}")
endif()


if(USE_LIBMODBUS)
  find_path(MODBUS_INCLUDE_DIR NAMES modbus.h PATH_SUFFIXES modbus REQUIRED)
  find_library(MODBUS_LIBRARY NAMES modbus REQUIRED)
  add_definitions(-DUSE_LIBMODBUS)
  list(APPEND OpenKAI_include ${MODBUS_INCLUDE_DIR})
  list(APPEND OpenKAI_lib ${MODBUS_LIBRARY})
  # Actuator and I/O drivers also need the wrapper without WITH_PROTOCOL.
  if(WITH_PROTOCOL OR WITH_ACTUATOR OR WITH_IO)
    list(APPEND OpenKAI_cpp src/Protocol/_Modbus.cpp)
  endif()
endif()

if(USE_OPEN3D)
  add_definitions(-DUSE_OPEN3D)
  set(Open3D_jsoncpp "/usr/include/jsoncpp" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${Open3D_jsoncpp})
  set(OpenKAI_lib ${OpenKAI_lib} Open3D)
endif()

if(USE_OPENCL)
  add_definitions(-DUSE_OPENCL)
  find_package(OpenCL REQUIRED)
  set(OpenKAI_include ${OpenKAI_include} ${OpenCL_INCLUDE_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${OpenCL_LIBRARIES})
endif()

if(USE_OPENCV)
  add_definitions(-DUSE_OPENCV)

  set(OpenCV_DIR "/usr/local/lib/cmake/opencv5" CACHE PATH "OpenCV 5 CMake package directory")
  set(OpenKAI_OPENCV_COMPONENTS
    core
    imgcodecs
    highgui
    imgproc
    videoio
    calib
    objdetect
    features
    dnn
  )

  if(USE_OPENCV_CONTRIB)
    add_definitions(-DUSE_OPENCV_CONTRIB)
    list(APPEND OpenKAI_OPENCV_COMPONENTS
      bgsegm
      tracking
      xobjdetect
    )
  endif()

  if(USE_CUDA)
    list(APPEND OpenKAI_OPENCV_COMPONENTS
      cudawarping
      cudaobjdetect
      cudaarithm
      cudabgsegm
      cudaimgproc
      cudaoptflow
      cudastereo
    )
  endif()

  find_package(OpenCV 5 REQUIRED CONFIG COMPONENTS ${OpenKAI_OPENCV_COMPONENTS})
  set(OpenKAI_include ${OpenKAI_include} ${OpenCV_INCLUDE_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${OpenCV_LIBS})
endif()

if(USE_ONNXRUNTIME)
  add_definitions(-DUSE_ONNXRUNTIME)
  set(ONNXRuntime_include "/usr/local/include/onnxruntime" CACHE STRING "")
  set(ONNXRuntime_lib "/usr/local/lib" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${ONNXRuntime_include})
  set(OpenKAI_libDir ${OpenKAI_libDir} ${ONNXRuntime_lib})
  set(OpenKAI_lib ${OpenKAI_lib} onnxruntime)
endif()

if(USE_ORBBEC)
  add_definitions(-DUSE_ORBBEC)
  set(Orbbec_include "/opt/OrbbecSDK/include" CACHE STRING "")
  set(Orbbec_lib "/opt/OrbbecSDK/lib" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${Orbbec_include})
  set(OpenKAI_libDir ${OpenKAI_libDir} ${Orbbec_lib})
  set(OpenKAI_lib ${OpenKAI_lib} OrbbecSDK)
endif()

if(USE_PCL)
  add_definitions(-DUSE_PCL)
  #find_package(PCL REQUIRED)
  find_package(PCL REQUIRED COMPONENTS common io filters)
  set(OpenKAI_include ${OpenKAI_include} ${PCL_INCLUDE_DIRS})
  set(OpenKAI_libDir ${OpenKAI_libDir} ${PCL_INCLUDE_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${PCL_LIBRARIES} ${PCL_COMMON_LIBRARIES} ${PCL_IO_LIBRARIES} ${PCL_FILTERS_LIBRARIES})
endif()

if(USE_REALSENSE)
  add_definitions(-DUSE_REALSENSE)
  find_package(realsense2 2.58.4 REQUIRED CONFIG)
  list(APPEND OpenKAI_lib realsense2::realsense2)
endif()

if(USE_SCEPTER_SDK)
  add_definitions(-DUSE_SCEPTER_SDK)
  set(ScepterSDK_root "ScepterSDK/BaseSDK/Ubuntu" CACHE STRING "")
  set(Scepter_include ${ScepterSDK_root}/Include)
  set(Scepter_lib ${ScepterSDK_root}/Lib)
  set(OpenKAI_include ${OpenKAI_include} ${Scepter_include})
  set(OpenKAI_libDir ${OpenKAI_libDir} ${Scepter_lib})
  set(OpenKAI_lib ${OpenKAI_lib} Scepter_api)
endif()

if(USE_SPOR_SENSOR_SDK)
  add_definitions(-DUSE_SPOR_SENSOR_SDK)
  find_package(SporSensorSDK REQUIRED CONFIG)
  list(APPEND OpenKAI_lib SporSensorSDK::spor_sensor)
endif()

if(USE_XDYNAMICS)
  add_definitions(-DUSE_XDYNAMICS)
  set(XDynamics_include "OpenKAI_exm/XDynamics_SDK/linux/xdyn_streamer_SDK_linux_V3.4.3.8/include" CACHE STRING "")
  set(XDynamics_lib "OpenKAI_exm/XDynamics_SDK/linux/xdyn_streamer_SDK_linux_V3.4.3.8/lib" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${XDynamics_include})
  set(OpenKAI_libDir ${OpenKAI_libDir} ${XDynamics_lib})
  set(OpenKAI_lib ${OpenKAI_lib} xdyn_streamer xdyn_rgbd)
endif()

if(USE_XARM)
  add_definitions(-DUSE_XARM)
  set(OpenKAI_lib ${OpenKAI_lib} xarm)
endif()

# Definitions
add_definitions(${OpenKAI_definitions})

# C/C++ settings
include_directories(${OpenKAI_include})

# Setting specific lib here
link_directories(${OpenKAI_libDir})

# Optional CUDA
if(USE_CUDA)
  find_package(CUDA)
  set(
    CUDA_NVCC_FLAGS
    ${CUDA_NVCC_FLAGS};
    -O3 -gencode arch=compute_${CUDA_ARCH},code=sm_${CUDA_ARCH}
  )
endif()

# Always build the framework as a shared library, without an entry point.
if(USE_CUDA)
  cuda_add_library(OpenKAI SHARED ${OpenKAI_cpp})
else()
  add_library(OpenKAI SHARED ${OpenKAI_cpp})
endif()
add_library(OpenKAI::OpenKAI ALIAS OpenKAI)

# SDKs without CMake targets keep their configured locations. Some SDKs live
# under the source tree, so restore their usage paths in the installed config
# instead of exporting them as OpenKAI's own include/library directories.
set(OpenKAI_dependency_include_dirs "")
foreach(directory IN LISTS OpenKAI_include)
  get_filename_component(directory "${directory}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  list(APPEND OpenKAI_dependency_include_dirs "${directory}")
endforeach()
set(OpenKAI_dependency_library_dirs "")
foreach(directory IN LISTS OpenKAI_libDir)
  get_filename_component(directory "${directory}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
  list(APPEND OpenKAI_dependency_library_dirs "${directory}")
endforeach()

# Support the installed <OpenKAI/...> header layout before installation too.
include(GNUInstallDirs)
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/include")
file(CREATE_LINK "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_BINARY_DIR}/include/OpenKAI" SYMBOLIC)
target_include_directories(OpenKAI PUBLIC
  "$<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>"
  "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
  "$<BUILD_INTERFACE:${OpenKAI_dependency_include_dirs}>")
target_link_directories(OpenKAI PUBLIC "$<BUILD_INTERFACE:${OpenKAI_dependency_library_dirs}>")
target_compile_features(OpenKAI PUBLIC cxx_std_17)
# Public headers must use the same feature definitions as the library.
get_directory_property(OpenKAI_compile_definitions COMPILE_DEFINITIONS)
target_compile_definitions(OpenKAI PUBLIC ${OpenKAI_compile_definitions})

target_link_libraries(OpenKAI ${OpenKAI_lib})

if(USE_MUJOCO)
  include(cmake/OpenKAIMuJoCo.cmake)
endif()

if(BUILD_EXECUTABLE)
  add_executable(OpenKAI_executable src/main.cpp)
  set_target_properties(OpenKAI_executable PROPERTIES OUTPUT_NAME OpenKAI)
  target_link_libraries(OpenKAI_executable PRIVATE OpenKAI::OpenKAI)
endif()

if(WITH_ACTUATOR AND WITH_IO AND WITH_PROTOCOL AND WITH_NET AND USE_WSSERVER)
  set(OpenKAI_ddsm_viewer ON)
endif()

if(OpenKAI_ddsm_viewer OR WITH_SENSOR OR WITH_UNIVERSE)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/common" "$<TARGET_FILE_DIR:OpenKAI>/html/common")
  install(DIRECTORY html/common DESTINATION ${CMAKE_INSTALL_BINDIR}/html)
endif()

if(OpenKAI_ddsm_viewer)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_DDSM" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_DDSM")
  install(DIRECTORY html/viewer/_DDSM DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
endif()

if(WITH_SENSOR)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_AFM711" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_AFM711")
  install(DIRECTORY html/viewer/_AFM711 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
endif()

if(WITH_UNIVERSE AND USE_MAVLINK)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/mavlink" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/mavlink")
endif()

if(WITH_UNIVERSE)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_SelectableOctGrid" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_SelectableOctGrid"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_GeometryBase" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_GeometryBase"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_Orbbec" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_Orbbec"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_RealSense" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_RealSense"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_Livox1" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_Livox1"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_Livox2" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_Livox2"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_E1R" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_E1R"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_Airy" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_Airy"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_GLIM" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_GLIM"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_Scepter" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_Scepter"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/_SporSensor" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/_SporSensor")
endif()

if(BUILD_SAMPLES)
  file(GLOB OpenKAI_sample_cmake_files CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/samples/*/CMakeLists.txt")
  foreach(sample_cmake_file IN LISTS OpenKAI_sample_cmake_files)
    get_filename_component(sample_dir "${sample_cmake_file}" DIRECTORY)
    get_filename_component(sample_name "${sample_dir}" NAME)
    add_subdirectory("${sample_dir}" "samples/${sample_name}")
  endforeach()
endif()

# Install
if(WITH_UNIVERSE)
  install(DIRECTORY html/viewer/_SelectableOctGrid DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_GeometryBase DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_Orbbec DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_RealSense DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_Livox1 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_Livox2 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_E1R DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_Airy DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_GLIM DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_Scepter DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/_SporSensor DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  if(USE_MAVLINK)
    install(DIRECTORY html/viewer/mavlink DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  endif()
endif()
# Preserve external SDK search paths for applications using the installed library.
set_target_properties(OpenKAI PROPERTIES
  VERSION ${PROJECT_VERSION}
  INSTALL_RPATH_USE_LINK_PATH TRUE)

install(TARGETS OpenKAI
  EXPORT OpenKAITargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_EXECUTABLE)
  install(TARGETS OpenKAI_executable
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/OpenKAI
  FILES_MATCHING
  PATTERN "*.h"
)

include(CMakePackageConfigHelpers)
set(OpenKAI_cmake_install_dir "${CMAKE_INSTALL_LIBDIR}/cmake/OpenKAI")
set(OpenKAI_config_file "${CMAKE_CURRENT_BINARY_DIR}/OpenKAIConfig.cmake")

configure_package_config_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/cmake/OpenKAIConfig.cmake.in"
  "${OpenKAI_config_file}"
  INSTALL_DESTINATION "${OpenKAI_cmake_install_dir}")

install(EXPORT OpenKAITargets
  FILE OpenKAITargets.cmake
  NAMESPACE OpenKAI::
  DESTINATION "${OpenKAI_cmake_install_dir}")

write_basic_package_version_file(
  "${CMAKE_CURRENT_BINARY_DIR}/OpenKAIConfigVersion.cmake"
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMinorVersion)
install(FILES
  "${OpenKAI_config_file}"
  "${CMAKE_CURRENT_BINARY_DIR}/OpenKAIConfigVersion.cmake"
  DESTINATION "${OpenKAI_cmake_install_dir}")
