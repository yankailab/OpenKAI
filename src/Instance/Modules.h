// Modules.h
// Created on: Nov 22, 2016
// Author: root

#ifndef OPENKAI_INSTANCE_MODULES_H
#define OPENKAI_INSTANCE_MODULES_H

#include "../Base/common.h"
#include "../UI/w_Console.h"

// modules

#include "../Universe/w_TransformRigid.h"

#include <string>

#ifdef WITH_UNIVERSE
#include "../Universe/Grid/w_OctreeGridBase.h"
#include "../Universe/Grid/w_OctreeGridPCL.h"
#include "../Universe/Grid/w_SelectableOctGridPCL.h"
#include "../Universe/Geometry/PointCloud/w_PCLFile.h"
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCMerge.h"
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCSend.h"
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCRecv.h"
#include "../Universe/Geometry/w_GeometryViewerBase.h"
#include "../UI/Viewer/Web/w_WebSelectableOctGrid.h"
#include "../UI/Viewer/Web/w_WebGeometry.h"
#ifdef USE_MAVLINK
#include "../UI/Viewer/Web/w_WebMavlinkStream.h"
#endif

#ifdef USE_OPEN3D
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCCrop.h"
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCRemove.h"
#include "../Universe/Geometry/PointCloud/Pipeline/w_PCDownSample.h"
#include "../Universe/Geometry/PointCloud/Registration/w_PCRegistCol.h"
#include "../Universe/Geometry/PointCloud/Registration/w_PCRegistICP.h"
#include "../Universe/Geometry/PointCloud/Registration/w_PCRegistGlobal.h"
#endif

#ifdef WITH_UI
#ifdef USE_IMGUI
#include "../UI/Viewer/ImGui/w_ImGuiSelectableOctGrid.h"
#endif
#endif

#endif

#ifdef WITH_ACTUATOR
#ifdef USE_LIBMODBUS
#include "../Actuator/w_IAI.h"
#include "../Actuator/w_OrientalMotor.h"
#include "../Actuator/w_HYMCURS485.h"
#include "../Actuator/Motor/w_ZLAC8015.h"
#include "../Actuator/Motor/w_ZLAC8015D.h"
#include "../Actuator/Motor/w_ZDMotor.h"
#endif
#include "../Actuator/Motor/w_DDSM.h"
#ifdef USE_FTSERVO
#include "../Actuator/w_FTServo.h"
#endif
#ifdef USE_XARM
#include "../Actuator/Articulated/w_XArm.h"
#endif
#endif

#ifdef WITH_AUTOPILOT
#include "../Autopilot/w_AutopilotBase.h"
#include "../Autopilot/Ground/w_ApDrive.h"
#endif

#if defined(WITH_ARDUPILOT) && defined(USE_MAVLINK)
#include "../Autopilot/FC/ArduPilot/w_APMavBase.h"
#include "../Autopilot/FC/ArduPilot/w_APMavCopter.h"
#include "../Autopilot/FC/ArduPilot/w_APMavRover.h"

#include "../Autopilot/FC/ArduPilot/w_APMavRcChannel.h"
#include "../Autopilot/FC/ArduPilot/w_APMavMission.h"
#include "../Autopilot/FC/ArduPilot/w_APMavMove.h"
#include "../Autopilot/FC/ArduPilot/w_APMavRelay.h"
#include "../Autopilot/FC/ArduPilot/w_APMavServo.h"
#ifdef USE_OPENCV
#include "../Autopilot/FC/ArduPilot/w_APMavDepthVision.h"
#ifdef USE_OPENCV_CONTRIB
#include "../Autopilot/FC/ArduPilot/w_APMavFollow.h"
#include "../Autopilot/FC/ArduPilot/w_APMavLand.h"
#endif // opencv_contrib
#endif // opencv
#ifdef WITH_SWARM
#endif
#ifdef WITH_NAVIGATION
#include "../Autopilot/FC/ArduPilot/w_APMavRTCM.h"
#include "../Autopilot/FC/ArduPilot/w_APMavVisionEstimate.h"
#endif // nav
#endif // WITH_ARDUPILOT

#ifdef WITH_COMPUTE
#ifdef USE_OPENCL
#include "../Compute/OpenCL/ClBase.h"
#endif
#endif

#ifdef WITH_CONTROL
// #include "../Control/PID.h"
#endif

#ifdef WITH_FILE
#endif

#ifdef WITH_DETECTOR
#ifdef USE_OPENCV
#include "../Detector/w_Contour.h"
#ifdef USE_ONNXRUNTIME
#include "../Detector/w_YOLO26DetectONNX.h"
#include "../Detector/w_YOLO26DepthEstONNX.h"
#endif
#ifdef USE_OPENCV_CONTRIB
#include "../Detector/w_ArUco.h"
#include "../Tracker/w_SingleTracker.h"
#endif
#endif
#endif

#ifdef WITH_FILTER
#endif

#ifdef WITH_IO
#ifdef USE_LIBMODBUS
#include "../IO/w_ADIOEBYTE.h"
#endif
#include "../IO/w_TCPServer.h"
#include "../IO/w_TCPClient.h"
#include "../IO/w_SerialPort.h"
#include "../IO/w_UDP.h"
#ifdef USE_WSSERVER
#include "../IO/w_WebSocket.h"
#include "../IO/w_WebSocketServer.h"
#endif
#endif

#ifdef WITH_NAVIGATION
#include "../Navigation/w_GPS.h"
#include "../Navigation/w_RTCMCast.h"
#include "../Navigation/w_GeoFence.h"
#endif

#if defined(WITH_SLAM)
#include "../SLAM/w_SLAMBase.h"
#if defined(USE_GLIM)
#include "../SLAM/w_GLIM.h"
#if defined(WITH_UNIVERSE)
#include "../UI/Viewer/Web/w_WebGLIM.h"
#endif
#endif
#endif

#ifdef WITH_NET
#include "../Net/w_HttpServer.h"
#include "../Net/w_Uploader.h"
#endif

#ifdef WITH_PROTOCOL
#include "../Protocol/w_USRCANET.h"
#include "../Protocol/w_SocketCAN.h"
#include "../Protocol/w_JSONBase.h"
#include "../Protocol/w_JSONCmd.h"
#ifdef USE_MAVLINK
#include "../Protocol/w_Mavlink.h"
#endif
#include "../Protocol/w_PWMIO.h"
#include "../Protocol/w_ProtocolBase.h"
#include "../Protocol/w_SBus.h"
#include "../Protocol/w_XBee.h"
#endif

#if defined(USE_LIBMODBUS) && (defined(WITH_PROTOCOL) || defined(WITH_ACTUATOR) || defined(WITH_IO))
#include "../Protocol/w_Modbus.h"
#endif

#ifdef WITH_SOLVER
#include "../Solver/w_SATBase.h"
#include "../Solver/w_IsingBase.h"
#endif

#ifdef WITH_SENSOR
#ifdef USE_LIBMODBUS
#include "../Sensor/Distance/w_LeddarVu.h"
#endif
#include "../Sensor/Distance/w_TOFSense.h"
#include "../Sensor/Radar/Nanoradar/w_AFM711.h"
#include "../Sensor/Distance/w_BenewakeTF.h"
#ifdef USE_SPOR_SENSOR_SDK
#include "../Sensor/LineScanner/w_SporSensor.h"
#endif
#if defined(WITH_UNIVERSE)
#include "../Sensor/LiDAR/Livox/Livox1/w_Livox1.h"
#include "../Sensor/LiDAR/Livox/Livox2/w_Livox2.h"
#include "../Sensor/LiDAR/RoboSense/E1R/w_E1R.h"
#include "../Sensor/LiDAR/RoboSense/Airy/w_Airy.h"
#endif // 3D
#endif // sensor

#ifdef WITH_SWARM
#include "../Swarm/w_SwarmBase.h"
#include "../Swarm/w_SwarmCtrl.h"
#endif

#ifdef WITH_TOOLS
#ifdef USE_OPENCV
#include "../Tools/w_CamCalib.h"
#if defined(WITH_UNIVERSE) && defined(USE_OPEN3D)
#include "../Tools/w_LCAlign.h"
#endif
#endif // OpenCV
#endif // tools

#ifdef WITH_UI
#ifdef USE_OPENCV
#include "../UI/w_OCVWindow.h"
#endif
#endif

#ifdef WITH_VISION
#ifdef USE_OPENCV
#include "../Vision/w_Camera.h"
#include "../Vision/w_HiKThermal.h"
#include "../Vision/w_VideoFile.h"
#include "../Vision/w_ImgFile.h"
#include "../Vision/w_GStreamer.h"
#include "../Vision/Pipeline/w_D2RGB.h"
#include "../Vision/Pipeline/w_ColorConvert.h"
#include "../Vision/Pipeline/w_Contrast.h"
#include "../Vision/Pipeline/w_Crop.h"
#include "../Vision/Pipeline/w_Erode.h"
#include "../Vision/Pipeline/w_HistEqualize.h"
#include "../Vision/Pipeline/w_Invert.h"
#include "../Vision/Pipeline/w_InRange.h"
#include "../Vision/Pipeline/w_Morphology.h"
#include "../Vision/Pipeline/w_Mask.h"
#include "../Vision/Pipeline/w_Resize.h"
#include "../Vision/Pipeline/w_Remap.h"
#include "../Vision/Pipeline/w_Rotate.h"
#include "../Vision/Pipeline/w_Threshold.h"
#include "../Vision/Pipeline/w_Thermal2RGB.h"
#ifdef USE_ORBBEC
#include "../Vision/RGBD/w_Orbbec.h"
#endif
#ifdef USE_REALSENSE
#include "../Vision/RGBD/w_RealSense.h"
#endif
#ifdef USE_SCEPTER_SDK
#include "../Vision/RGBD/w_Scepter.h"
#endif
#ifdef USE_XDYNAMICS
#include "../Vision/RGBD/w_XDynamics.h"
#endif

#endif // opencv
#endif // vision

#define ADD_MODULE(moduleType)           \
	if (name == #moduleType)             \
	{                                    \
		return createInst<moduleType>(); \
	}

namespace kai
{

	class Modules
	{
	public:
		Modules();
		virtual ~Modules();
		w_ModuleBase *createInstance(const string &name);

	private:
		template <typename T>
		w_ModuleBase *createInst(void);
	};

}

#endif
