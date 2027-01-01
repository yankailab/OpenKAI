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
option(USE_GPHOTO2 "Build the local gphoto2 library and command-line tools" OFF)
option(USE_GLOG "Use glog" ON)
option(USE_JETSON_INFERENCE "Use Jetson Inference" OFF)
option(USE_LIBMODBUS "Use libmodbus" OFF)
option(USE_M4RI "Use M4RI" OFF)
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

# Compile-time requirements of samples/APRoverLiDAR.
if(BUILD_SAMPLES)
  set(WITH_ARDUPILOT ON)
  set(WITH_AUTOPILOT ON)
  set(WITH_IO ON)
  set(WITH_NAVIGATION ON)
  set(WITH_PROTOCOL ON)
  set(WITH_UNIVERSE ON)
  set(USE_MAVLINK ON)
endif()

# All modules
if(WITH_ALL_MODULES)
  set(USE_OPENCV ON)
  set(USE_OPENCV_CONTRIB ON)
  set(WITH_ACTUATOR ON)
  set(WITH_AUTOPILOT ON)
  set(WITH_ARDUPILOT ON)
  set(WITH_CONTROL ON)
  set(WITH_DETECTOR ON)
  set(WITH_FILE ON)
  set(WITH_FILTER ON)
  set(WITH_IO ON)
  set(WITH_NAVIGATION ON)
  set(WITH_NET ON)
  set(WITH_PROTOCOL ON)
  set(WITH_SENSOR ON)
  set(WITH_SLAM ON)
  set(WITH_SOLVER ON)
  set(WITH_SWARM ON)
  set(WITH_UI ON)
  set(WITH_UNIVERSE ON)
  set(WITH_VISION ON)
endif()

if(USE_OPENCV_CONTRIB)
  set(USE_OPENCV ON)
endif()

include(cmake/OpenKAIThirdParty.cmake)
openkai_clone(eigen https://gitlab.com/libeigen/eigen.git TAG 5.0.1)
openkai_build(eigen ARGS
  -DEIGEN_BUILD_BLAS=OFF -DEIGEN_BUILD_LAPACK=OFF
  -DEIGEN_BUILD_TESTING=OFF -DBUILD_TESTING=OFF)
set(Eigen3_DIR "${OPENKAI_PREFIX}/share/eigen3/cmake")
# Eigen 5 retains the Eigen3 package name and Eigen3::Eigen target.
find_package(Eigen3 5 REQUIRED CONFIG NO_DEFAULT_PATH)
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

set(OpenKAI_install_rpath "${OPENKAI_PREFIX}/lib")
set(OpenKAI_libDir "")
set(OpenKAI_include "")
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
	src/UI/w_Console.cpp
	src/File/w_FileBase.cpp
)

list(APPEND OpenKAI_cpp
  src/Universe/w_TransformRigid.cpp
  src/DataObject/d_BBoxStream.cpp
  src/DataObject/d_BytePacketStream.cpp
  src/DataObject/d_CANFrameStream.cpp
  src/DataObject/d_RadarObjStream.cpp
  src/DataObject/d_DataObjBase.cpp
  src/DataObject/d_DataObjStream.cpp
  src/DataObject/d_IMUStream.cpp
  src/DataObject/d_LineFrame.cpp
  src/DataObject/d_PCLFrame.cpp
  src/DataObject/d_PCLStream.cpp
  src/DataObject/d_PCLMap.cpp
  src/DataObject/d_SharedMemoryFrame.cpp
  src/DataObject/d_UGLIDCellStream.cpp
)

if(USE_MAVLINK)
  list(APPEND OpenKAI_cpp
  src/DataObject/d_MavlinkStream.cpp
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
  src/DataObject/Mavlink/MavGpsRTCMData.cpp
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
  src/DataObject/d_RGBFrame.cpp
  src/DataObject/d_RGBDFrame.cpp
)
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
	src/UI/Viewer/Web/w_WebSelectableOctGrid.cpp
	src/UI/Viewer/SelectableOctGridSources.cpp
	src/UI/Viewer/Web/w_WebGeometry.cpp
  src/Universe/Grid/w_OctreeGridBase.cpp
	src/Universe/Grid/w_OctreeGridPCL.cpp
	src/Universe/Grid/w_SelectableOctGridPCL.cpp
	src/Universe/Geometry/PointCloud/w_PCLFile.cpp
	src/Universe/Geometry/PointCloud/Pipeline/w_PCMerge.cpp
	src/Universe/Geometry/PointCloud/Pipeline/w_PCSend.cpp
	src/Universe/Geometry/PointCloud/Pipeline/w_PCRecv.cpp
	src/Universe/Geometry/w_GeometryViewerBase.cpp
  )

  if(USE_MAVLINK)
    list(APPEND OpenKAI_cpp
      src/UI/Viewer/Web/w_WebMavlinkStream.cpp
      src/UI/Viewer/Web/WebMavlinkProtocol.cpp
    )
  endif()

  if(WITH_UI)
    if(USE_IMGUI)
      list(APPEND OpenKAI_cpp
			src/UI/Viewer/ImGui/w_ImGuiSelectableOctGrid.cpp
			src/UI/Viewer/ImGui/ImGuiGLRenderer.cpp
			src/UI/Viewer/ImGui/ImGuiBackend.cpp
      )
    endif() # imgui
  endif() # ui

  if(USE_OPEN3D)
    list(APPEND OpenKAI_cpp
		src/Universe/Geometry/PointCloud/Pipeline/w_PCCrop.cpp
		src/Universe/Geometry/PointCloud/Pipeline/w_PCRemove.cpp
		src/Universe/Geometry/PointCloud/Pipeline/w_PCDownSample.cpp
		src/Universe/Geometry/PointCloud/Registration/w_PCRegistCol.cpp
		src/Universe/Geometry/PointCloud/Registration/w_PCRegistICP.cpp
		src/Universe/Geometry/PointCloud/Registration/w_PCRegistGlobal.cpp
      )
  endif()
endif()

if(WITH_ACTUATOR)
  add_definitions(-DWITH_ACTUATOR)
  list(APPEND OpenKAI_cpp
	src/Actuator/w_ActuatorBase.cpp
	src/Actuator/Motor/w_DDSM.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp
		src/Actuator/w_IAI.cpp
		src/Actuator/w_OrientalMotor.cpp
		src/Actuator/w_HYMCURS485.cpp
		src/Actuator/Motor/w_ZLAC8015.cpp
		src/Actuator/Motor/w_ZLAC8015D.cpp
		src/Actuator/Motor/w_ZDMotor.cpp
    )
  endif()
  if(USE_FTSERVO)
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
      message(FATAL_ERROR "USE_FTSERVO requires Linux (FTServo_Linux serial transport)")
    endif()
    openkai_clone(FTServo_Linux https://github.com/ftservo/FTServo_Linux.git)
    set(ftservo_src "${OPENKAI_3RDPARTY}/FTServo_Linux/src")
    # Compile the upstream sources as part of OpenKAI; no separate SDK build.
    file(GLOB FTServo_sources CONFIGURE_DEPENDS
      "${ftservo_src}/*.cpp" "${ftservo_src}/*.h")
    add_definitions(-DUSE_FTSERVO)
    list(APPEND OpenKAI_include "${ftservo_src}")
    list(APPEND OpenKAI_cpp src/Actuator/w_FTServo.cpp ${FTServo_sources})
  endif()
  if(USE_XARM)
    list(APPEND OpenKAI_cpp
		src/Actuator/Articulated/w_XArm.cpp
    )
  endif()
endif()

if(WITH_AUTOPILOT)
  add_definitions(-DWITH_AUTOPILOT)
  file(GLOB_RECURSE Autopilot_cpp src/Autopilot/*.cpp src/Autopilot/*.cc src/Autopilot/*.c)
  # ArduPilot sources are selected with their dependencies below.
  list(FILTER Autopilot_cpp EXCLUDE REGEX "/FC/ArduPilot/")
  list(APPEND OpenKAI_cpp ${Autopilot_cpp})
  # w_ApDrive needs the base class even without the hardware actuators.
  if(NOT WITH_ACTUATOR)
    list(APPEND OpenKAI_cpp src/Actuator/w_ActuatorBase.cpp)
  endif()
endif()

if(WITH_ARDUPILOT AND USE_MAVLINK)
  add_definitions(-DWITH_ARDUPILOT)
  list(APPEND OpenKAI_cpp
      src/Autopilot/FC/ArduPilot/w_APMavBase.cpp
      src/Autopilot/FC/ArduPilot/w_APMavCopter.cpp
      src/Autopilot/FC/ArduPilot/w_APMavRover.cpp
      src/Autopilot/FC/ArduPilot/w_APMavMission.cpp
      src/Autopilot/FC/ArduPilot/w_APMavMove.cpp
      src/Autopilot/FC/ArduPilot/w_APMavRcChannel.cpp
      src/Autopilot/FC/ArduPilot/w_APMavRelay.cpp
      src/Autopilot/FC/ArduPilot/w_APMavServo.cpp
  )
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/w_APMavDepthVision.cpp
    )
    if(USE_OPENCV_CONTRIB)
      list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/w_APMavFollow.cpp
		src/Autopilot/FC/ArduPilot/w_APMavLand.cpp
      )
    endif() #opencv_contrib
  endif() #opencv
  if(WITH_NAVIGATION)
    list(APPEND OpenKAI_cpp
		src/Autopilot/FC/ArduPilot/w_APMavRTCM.cpp
		src/Autopilot/FC/ArduPilot/w_APMavVisionEstimate.cpp
    )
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
      src/Detector/w_DetectorBase.cpp
      src/Detector/w_Contour.cpp
    )
    if(USE_ONNXRUNTIME)
      list(APPEND OpenKAI_cpp
		    src/Detector/w_YOLO26DetectONNX.cpp
		    src/Detector/w_YOLO26DepthEstONNX.cpp
      )
    endif()

    if(USE_OPENCV_CONTRIB)
      list(APPEND OpenKAI_cpp
        src/Detector/w_ArUco.cpp
        src/Tracker/w_TrackerBase.cpp
        src/Tracker/w_SingleTracker.cpp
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
	src/IO/w_ADIOBase.cpp
	src/IO/w_IOBase.cpp
	src/IO/w_SerialPort.cpp
	src/IO/w_TCPClient.cpp
	src/IO/w_TCPServer.cpp
	src/IO/w_UDP.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp src/IO/w_ADIOEBYTE.cpp)
  endif()
  if(USE_WSSERVER)
    add_definitions(-DUSE_WSSERVER)
    list(APPEND OpenKAI_cpp
		src/IO/w_WebSocket.cpp
		src/IO/w_WebSocketServer.cpp
    )
  endif()
endif()

if(WITH_NAVIGATION)
  add_definitions(-DWITH_NAVIGATION)
  file(GLOB_RECURSE Dependencies_nav src/Dependencies/minmea.c)
  list(APPEND OpenKAI_cpp
	${Dependencies_nav}
	src/Navigation/w_NavBase.cpp
	src/Navigation/w_GPS.cpp
	src/Navigation/w_RTCMCast.cpp
	src/Navigation/w_GeoFence.cpp
  )
endif()

if(WITH_SLAM)
  add_definitions(-DWITH_SLAM)
  list(APPEND OpenKAI_cpp
	src/SLAM/w_SLAMBase.cpp
  )
  if(NOT WITH_NAVIGATION)
    list(APPEND OpenKAI_cpp
		src/Navigation/w_NavBase.cpp
    )
  endif()
  if(NOT WITH_PROTOCOL)
    list(APPEND OpenKAI_cpp
		src/Protocol/w_ProtocolBase.cpp
		src/Protocol/w_JSONBase.cpp
    )
  endif()
  if(NOT WITH_IO)
    list(APPEND OpenKAI_cpp
		src/IO/w_IOBase.cpp
    )
  endif()
  if(NOT WITH_UNIVERSE)
    list(APPEND OpenKAI_cpp
		src/Universe/Geometry/PointCloud/w_PCLFile.cpp
    )
  endif()
  if(USE_GLIM)
    list(APPEND OpenKAI_cpp
		src/SLAM/w_GLIM.cpp
    )
    # WITH_UNIVERSE supplies the common HTTP server and camera configuration.
    if(WITH_UNIVERSE)
      list(APPEND OpenKAI_cpp
		src/UI/Viewer/Web/w_WebGLIM.cpp
      )
    endif()
  endif()
endif()

if(WITH_NET)
  add_definitions(-DWITH_NET)
  list(APPEND OpenKAI_cpp
	src/Net/w_HttpServer.cpp
	src/Net/base64.cpp
	src/Net/w_Uploader.cpp
	src/Net/HttpClient.cpp
  )
  set(OpenKAI_lib ${OpenKAI_lib} event event_core)
endif()

if(WITH_PROTOCOL)
  add_definitions(-DWITH_PROTOCOL)
  file(GLOB_RECURSE Protocol_cpp CONFIGURE_DEPENDS src/Protocol/*.cpp src/Protocol/*.cc src/Protocol/*.c)
  # The Modbus wrapper is added with its dependency below.
  list(REMOVE_ITEM Protocol_cpp "${CMAKE_CURRENT_SOURCE_DIR}/src/Protocol/w_Modbus.cpp")
  if(NOT USE_MAVLINK)
    list(REMOVE_ITEM Protocol_cpp "${CMAKE_CURRENT_SOURCE_DIR}/src/Protocol/w_Mavlink.cpp")
  endif()
  list(APPEND OpenKAI_cpp
	${Protocol_cpp}
  )
endif()

if(WITH_SOLVER)
  add_definitions(-DWITH_SOLVER)
  list(APPEND OpenKAI_cpp
	src/Solver/w_SATBase.cpp
	src/Solver/w_IsingBase.cpp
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
	src/Sensor/Distance/w_TOFSense.cpp
	src/Sensor/Radar/Nanoradar/w_AFM711.cpp
	src/Sensor/Distance/w_BenewakeTF.cpp
  )
  if(USE_LIBMODBUS)
    list(APPEND OpenKAI_cpp src/Sensor/Distance/w_LeddarVu.cpp)
  endif()
  if(USE_SPOR_SENSOR_SDK)
    list(APPEND OpenKAI_cpp src/Sensor/LineScanner/w_SporSensor.cpp)
  endif()
  if(WITH_UNIVERSE)
    list(APPEND OpenKAI_cpp
		src/Sensor/LiDAR/Livox/Livox1/w_Livox1.cpp
		src/Sensor/LiDAR/Livox/Livox2/w_Livox2.cpp
		src/Sensor/LiDAR/RoboSense/E1R/w_E1R.cpp
		src/Sensor/LiDAR/RoboSense/Airy/w_Airy.cpp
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
		src/Tools/w_CamCalib.cpp
    )
    if(WITH_UNIVERSE AND USE_OPEN3D)
      list(APPEND OpenKAI_cpp
		src/Tools/w_LCAlign.cpp
      )
    endif()
  endif()
endif()

if(WITH_UI)
  add_definitions(-DWITH_UI)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
		src/UI/w_OCVWindow.cpp
    )
  endif()
endif()

if(WITH_VISION)
  add_definitions(-DWITH_VISION)
  if(USE_OPENCV)
    list(APPEND OpenKAI_cpp
	  src/Vision/w_RGBBase.cpp
	  src/Vision/RGBD/w_RGBDBase.cpp
		src/Vision/w_Camera.cpp
		src/Vision/w_HiKThermal.cpp
		src/Vision/w_VideoFile.cpp
		src/Vision/w_ImgFile.cpp
		src/Vision/w_GStreamer.cpp
		src/Vision/Pipeline/w_D2RGB.cpp
		src/Vision/Pipeline/w_Contrast.cpp
		src/Vision/Pipeline/w_ColorConvert.cpp
		src/Vision/Pipeline/w_Crop.cpp
		src/Vision/Pipeline/w_Erode.cpp
		src/Vision/Pipeline/w_HistEqualize.cpp
		src/Vision/Pipeline/w_Invert.cpp
		src/Vision/Pipeline/w_InRange.cpp
		src/Vision/Pipeline/w_Morphology.cpp
		src/Vision/Pipeline/w_Mask.cpp
		src/Vision/Pipeline/w_Resize.cpp
		src/Vision/Pipeline/w_Remap.cpp
		src/Vision/Pipeline/w_Rotate.cpp
		src/Vision/Pipeline/w_Threshold.cpp
		src/Vision/Pipeline/w_Thermal2RGB.cpp
    )
    if(USE_ORBBEC)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/w_Orbbec.cpp)
    endif()
    if(USE_REALSENSE)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/w_RealSense.cpp)
     endif()
    if(USE_SCEPTER_SDK)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/w_Scepter.cpp)
     endif()
    if(USE_XDYNAMICS)
     list(APPEND OpenKAI_cpp src/Vision/RGBD/w_XDynamics.cpp)
   endif()
  endif() # opencv
endif()

# Dependencies

if(USE_CUDA)
  add_definitions(-DUSE_CUDA)
  set(CUDA_include "/usr/local/cuda/include" CACHE STRING "")
  set(OpenKAI_include ${OpenKAI_include} ${CUDA_include})
  if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm|aarch64|ARM)")
    set(default_cuda_arch 72)
  else()
    set(default_cuda_arch 86)
  endif()
  set(CUDA_ARCH "${default_cuda_arch}" CACHE STRING "CUDA compute capability, e.g. 86")
endif()

if(USE_GPHOTO2)
  openkai_clone(libgphoto2 https://github.com/gphoto/libgphoto2.git TAG libgphoto2-2_5_31-release)
  openkai_autotools(libgphoto2)
  openkai_clone(gphoto2 https://github.com/gphoto/gphoto2.git TAG gphoto2-2_5_28-release)
  openkai_autotools(gphoto2)
endif()

if(USE_GLOG)
  add_definitions(-DUSE_GLOG)
  set(OpenKAI_lib ${OpenKAI_lib} glog)
endif()

if(WITH_SLAM AND USE_GLIM)
  include(cmake/OpenKAIGLIM.cmake)
  set(glim_DIR "${OPENKAI_PREFIX}/lib/cmake/glim")
  find_package(glim REQUIRED CONFIG NO_DEFAULT_PATH)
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
  list(APPEND OpenKAI_include "${OPENKAI_PREFIX}/include")
endif()

if(USE_IMGUI)
  add_definitions(-DUSE_IMGUI)
  set(IMGUI_BACKEND "GLFW" CACHE STRING "Dear ImGui platform backend: GLFW or SDL2")
  set_property(CACHE IMGUI_BACKEND PROPERTY STRINGS GLFW SDL2)
  set(IMGUI_RENDERER "OPENGL" CACHE STRING "Dear ImGui renderer backend: OPENGL or OPENGLES")
  set_property(CACHE IMGUI_RENDERER PROPERTY STRINGS OPENGL OPENGLES)

  string(TOUPPER "${IMGUI_BACKEND}" IMGUI_BACKEND_UPPER)
  string(TOUPPER "${IMGUI_RENDERER}" IMGUI_RENDERER_UPPER)

  if(NOT IMGUI_BACKEND_UPPER STREQUAL "GLFW" AND NOT IMGUI_BACKEND_UPPER STREQUAL "SDL2")
    message(FATAL_ERROR "IMGUI_BACKEND must be GLFW or SDL2")
  endif()

  if(NOT IMGUI_RENDERER_UPPER STREQUAL "OPENGL" AND NOT IMGUI_RENDERER_UPPER STREQUAL "OPENGLES")
    message(FATAL_ERROR "IMGUI_RENDERER must be OPENGL or OPENGLES")
  endif()

  openkai_clone(imgui https://github.com/ocornut/imgui.git)
  set(IMGUI_DIR "${OPENKAI_3RDPARTY}/imgui")
  list(APPEND OpenKAI_include "${IMGUI_DIR}" "${IMGUI_DIR}/backends")
  list(APPEND OpenKAI_cpp
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp")

  if(IMGUI_BACKEND_UPPER STREQUAL "GLFW")
    add_definitions(-DOKAI_IMGUI_BACKEND_GLFW)
    list(APPEND OpenKAI_cpp "${IMGUI_DIR}/backends/imgui_impl_glfw.cpp")
    find_package(glfw3 REQUIRED)
    list(APPEND OpenKAI_lib glfw)
  elseif(IMGUI_BACKEND_UPPER STREQUAL "SDL2")
    add_definitions(-DOKAI_IMGUI_BACKEND_SDL)
    list(APPEND OpenKAI_cpp "${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED sdl2)
    set(OpenKAI_include ${OpenKAI_include} ${SDL2_INCLUDE_DIRS})
    set(OpenKAI_libDir ${OpenKAI_libDir} ${SDL2_LIBRARY_DIRS})
    set(OpenKAI_lib ${OpenKAI_lib} ${SDL2_LIBRARIES})
  endif()

  if(IMGUI_RENDERER_UPPER STREQUAL "OPENGL")
    add_definitions(-DOKAI_IMGUI_RENDERER_OPENGL)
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

if(USE_M4RI)
  openkai_clone(m4ri https://github.com/malb/m4ri.git)
  openkai_autotools(m4ri CHECK)
  add_definitions(-DUSE_M4RI)
  list(APPEND OpenKAI_include "${OPENKAI_PREFIX}/include")
  list(APPEND OpenKAI_lib "${OPENKAI_PREFIX}/lib/libm4ri.so")
endif()

if(USE_MAVLINK)
  openkai_clone(c_library_v2 https://github.com/mavlink/c_library_v2.git)
  add_definitions(-DUSE_MAVLINK)
  list(APPEND OpenKAI_include "${OPENKAI_3RDPARTY}/c_library_v2")
endif()

if(USE_LIBMODBUS)
  openkai_clone(libmodbus https://github.com/stephane/libmodbus.git)
  openkai_autotools(libmodbus)
  add_definitions(-DUSE_LIBMODBUS)
  list(APPEND OpenKAI_include "${OPENKAI_PREFIX}/include/modbus")
  list(APPEND OpenKAI_lib "${OPENKAI_PREFIX}/lib/libmodbus.so")
  # Actuator and I/O drivers also need the wrapper without WITH_PROTOCOL.
  if(WITH_PROTOCOL OR WITH_ACTUATOR OR WITH_IO)
    list(APPEND OpenKAI_cpp src/Protocol/w_Modbus.cpp)
  endif()
endif()

if(USE_OPEN3D)
  add_definitions(-DUSE_OPEN3D)
  include(cmake/OpenKAIOpen3D.cmake)
  set(Open3D_DIR "${OPENKAI_PREFIX}/lib/cmake/Open3D")
  find_package(Open3D REQUIRED CONFIG NO_DEFAULT_PATH)
  list(APPEND OpenKAI_include /usr/include/jsoncpp)
  list(APPEND OpenKAI_lib Open3D::Open3D)
endif()

if(USE_OPENCL)
  add_definitions(-DUSE_OPENCL)
  find_package(OpenCL REQUIRED)
  set(OpenKAI_include ${OpenKAI_include} ${OpenCL_INCLUDE_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${OpenCL_LIBRARIES})
endif()

if(USE_OPENCV)
  add_definitions(-DUSE_OPENCV)

  include(cmake/OpenKAIOpenCV.cmake)
  set(OpenCV_DIR "${OPENKAI_PREFIX}/lib/cmake/opencv5")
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

  find_package(OpenCV 5 REQUIRED CONFIG COMPONENTS ${OpenKAI_OPENCV_COMPONENTS} NO_DEFAULT_PATH)
  set(OpenKAI_include ${OpenKAI_include} ${OpenCV_INCLUDE_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${OpenCV_LIBS})
endif()

if(USE_ONNXRUNTIME)
  add_definitions(-DUSE_ONNXRUNTIME)
  # The documented ONNX Runtime download is a binary archive, not a Git checkout.
  find_path(ONNXRuntime_include onnxruntime_cxx_api.h
    HINTS "${OPENKAI_3RDPARTY}/onnxruntime/include" PATH_SUFFIXES onnxruntime REQUIRED)
  find_library(ONNXRuntime_LIBRARY onnxruntime
    HINTS "${OPENKAI_3RDPARTY}/onnxruntime/lib" "${ONNXRuntime_lib}" REQUIRED)
  get_filename_component(ort_lib "${ONNXRuntime_LIBRARY}" DIRECTORY)
  list(APPEND OpenKAI_install_rpath "${ort_lib}")
  list(APPEND OpenKAI_include "${ONNXRuntime_include}")
  list(APPEND OpenKAI_lib "${ONNXRuntime_LIBRARY}")
endif()

include(cmake/OpenKAIHardware.cmake)
include(cmake/OpenKAICameras.cmake)

if(USE_PCL)
  add_definitions(-DUSE_PCL)
  find_package(PCL REQUIRED COMPONENTS common io filters)
  set(OpenKAI_include ${OpenKAI_include} ${PCL_INCLUDE_DIRS})
  list(APPEND OpenKAI_libDir ${PCL_LIBRARY_DIRS})
  set(OpenKAI_lib ${OpenKAI_lib} ${PCL_LIBRARIES} ${PCL_COMMON_LIBRARIES} ${PCL_IO_LIBRARIES} ${PCL_FILTERS_LIBRARIES})
endif()

if(USE_SPOR_SENSOR_SDK)
  openkai_clone(SporSensorSDK https://github.com/yankailab/SporSensorSDK.git)
  openkai_build(SporSensorSDK ARGS -DBUILD_TESTING=OFF)
  set(SporSensorSDK_DIR "${OPENKAI_PREFIX}/lib/cmake/SporSensorSDK")
  find_package(SporSensorSDK REQUIRED CONFIG NO_DEFAULT_PATH)
  add_definitions(-DUSE_SPOR_SENSOR_SDK)
  list(APPEND OpenKAI_lib SporSensorSDK::spor_sensor)
endif()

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

# Use dynamic TLS descriptors for the private JSON reply scope. This keeps
# late loading possible without a new direct dependency on the ELF loader.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
  include(CheckCXXCompilerFlag)
  check_cxx_compiler_flag("-mtls-dialect=gnu2" OPENKAI_HAS_GNU2_TLS)
  if(OPENKAI_HAS_GNU2_TLS)
    # The guard is inline so drivers can also be linked independently.
    # Apply the dialect only where the reply pointer is read or written.
    set_property(SOURCE
      src/Instance/JsonOrder.cpp
      src/Actuator/Motor/w_DDSM.cpp
      src/Actuator/w_ActuatorBase.cpp
      src/SLAM/w_GLIM.cpp
      src/Sensor/LiDAR/Livox/Livox1/w_Livox1.cpp
      src/Sensor/LiDAR/Livox/Livox2/w_Livox2.cpp
      src/Sensor/LiDAR/RoboSense/Airy/w_Airy.cpp
      src/Sensor/LiDAR/RoboSense/E1R/w_E1R.cpp
      src/Vision/RGBD/w_Orbbec.cpp
      src/Vision/RGBD/w_RealSense.cpp
      src/Vision/RGBD/w_Scepter.cpp
      APPEND PROPERTY COMPILE_OPTIONS "-mtls-dialect=gnu2")
  endif()
endif()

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
      "${PROJECT_SOURCE_DIR}/html/viewer/w_DDSM" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_DDSM")
  install(DIRECTORY html/viewer/w_DDSM DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
endif()

if(WITH_SENSOR)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_AFM711" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_AFM711")
  install(DIRECTORY html/viewer/w_AFM711 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
endif()

if(WITH_UNIVERSE AND USE_MAVLINK)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/mavlink" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/mavlink")
endif()

if(WITH_UNIVERSE)
  add_custom_command(TARGET OpenKAI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_SelectableOctGrid" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_SelectableOctGrid"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_GeometryBase" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_GeometryBase"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_Orbbec" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_Orbbec"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_RealSense" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_RealSense"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_Livox1" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_Livox1"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_Livox2" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_Livox2"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_E1R" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_E1R"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_Airy" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_Airy"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_GLIM" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_GLIM"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_Scepter" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_Scepter"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
      "${PROJECT_SOURCE_DIR}/html/viewer/w_SporSensor" "$<TARGET_FILE_DIR:OpenKAI>/html/viewer/w_SporSensor")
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
  install(DIRECTORY html/viewer/w_SelectableOctGrid DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_GeometryBase DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_Orbbec DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_RealSense DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_Livox1 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_Livox2 DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_E1R DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_Airy DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_GLIM DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_Scepter DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  install(DIRECTORY html/viewer/w_SporSensor DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  if(USE_MAVLINK)
    install(DIRECTORY html/viewer/mavlink DESTINATION ${CMAKE_INSTALL_BINDIR}/html/viewer)
  endif()
endif()
# Preserve external SDK search paths for applications using the installed library.
set_target_properties(OpenKAI PROPERTIES
  VERSION ${PROJECT_VERSION}
  INSTALL_RPATH "${OpenKAI_install_rpath}"
  INSTALL_RPATH_USE_LINK_PATH TRUE)

install(TARGETS OpenKAI
  EXPORT OpenKAITargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(BUILD_EXECUTABLE)
  set_target_properties(OpenKAI_executable PROPERTIES
    INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR};${OpenKAI_install_rpath}")
  install(TARGETS OpenKAI_executable
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/src/
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/OpenKAI
  FILES_MATCHING
  PATTERN "*.h"
  PATTERN "JsonOrder.h" EXCLUDE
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
