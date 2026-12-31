/*
 * Modules.cpp
 *
 *  Created on: Nov 22, 2016
 *      Author: yankai
 */

#include "Modules.h"

namespace kai
{

	Modules::Modules()
	{
	}

	Modules::~Modules()
	{
	}

	w_ModuleBase *Modules::createInstance(const string &name)
	{
		IF_N(name.empty());

		ADD_MODULE(w_Console);
		ADD_MODULE(w_TransformRigid);

		// modules

#ifdef WITH_UNIVERSE
		ADD_MODULE(w_OctreeGridBase);
		ADD_MODULE(w_OctreeGridPCL);
		ADD_MODULE(w_SelectableOctGridPCL);
		ADD_MODULE(w_PCLFile);
		ADD_MODULE(w_PCMerge);
		ADD_MODULE(w_PCSend);
		ADD_MODULE(w_PCRecv);
		ADD_MODULE(w_GeometryViewerBase);
		ADD_MODULE(w_WebSelectableOctGrid);
		ADD_MODULE(w_WebGeometry);
#ifdef USE_MAVLINK
		ADD_MODULE(w_WebMavlinkStream);
#endif

#ifdef USE_OPEN3D
		ADD_MODULE(w_PCCrop);
		ADD_MODULE(w_PCRemove);
		ADD_MODULE(w_PCDownSample);
		ADD_MODULE(w_PCRegistCol);
		ADD_MODULE(w_PCRegistICP);
		ADD_MODULE(w_PCRegistGlobal);
#endif

#ifdef WITH_UI
#ifdef USE_IMGUI
		ADD_MODULE(w_ImGuiSelectableOctGrid);
#endif
#endif
#endif

#ifdef WITH_ACTUATOR
#ifdef USE_LIBMODBUS
		ADD_MODULE(w_IAI);
		ADD_MODULE(w_OrientalMotor);
		ADD_MODULE(w_HYMCURS485);
		ADD_MODULE(w_ZLAC8015);
		ADD_MODULE(w_ZLAC8015D);
		ADD_MODULE(w_ZDMotor);
#endif
		ADD_MODULE(w_DDSM);
#ifdef USE_FTSERVO
		ADD_MODULE(w_FTServo);
#endif
#ifdef USE_XARM
		ADD_MODULE(w_XArm);
#endif
#endif

#ifdef WITH_AUTOPILOT
		ADD_MODULE(w_AutopilotBase);
		ADD_MODULE(w_ApDrive);
#endif

#if defined(WITH_ARDUPILOT) && defined(USE_MAVLINK)
		ADD_MODULE(w_APMavBase);
		ADD_MODULE(w_APMavCopter);
		ADD_MODULE(w_APMavRover);

		ADD_MODULE(w_APMavRcChannel);
		ADD_MODULE(w_APMavMission);
		ADD_MODULE(w_APMavMove);
		ADD_MODULE(w_APMavRelay);
		ADD_MODULE(w_APMavServo);
#ifdef USE_OPENCV
		ADD_MODULE(w_APMavDepthVision);
#ifdef USE_OPENCV_CONTRIB
		ADD_MODULE(w_APMavFollow);
		ADD_MODULE(w_APMavLand);
#endif // opencv_contrib
#endif // opencv
#ifdef WITH_NAVIGATION
		ADD_MODULE(w_APMavRTCM);
		ADD_MODULE(w_APMavVisionEstimate);
#endif // nav
#endif // apMavlink

#ifdef WITH_COMPUTE
#ifdef USE_OPENCL
		ADD_MODULE(ClBase);
#endif
#endif

#ifdef WITH_CONTROL
//		ADD_MODULE(PID);
#endif

#ifdef WITH_FILE
#endif

#ifdef WITH_DETECTOR
#ifdef USE_OPENCV
#ifdef USE_ONNXRUNTIME
		ADD_MODULE(w_YOLO26DetectONNX);
		ADD_MODULE(w_YOLO26DepthEstONNX);
#endif
		ADD_MODULE(w_Contour);
#ifdef USE_OPENCV_CONTRIB
		ADD_MODULE(w_ArUco);
		ADD_MODULE(w_SingleTracker);
#endif
#endif // USE_OPENCV
#endif

#ifdef WITH_FILTER
#endif

#ifdef WITH_IO
#ifdef USE_LIBMODBUS
		ADD_MODULE(w_ADIOEBYTE);
#endif
		ADD_MODULE(w_SerialPort);
		ADD_MODULE(w_TCPServer);
		ADD_MODULE(w_TCPClient);
		ADD_MODULE(w_UDP);
#ifdef USE_WSSERVER
		ADD_MODULE(w_WebSocket);
		ADD_MODULE(w_WebSocketServer);
#endif
#endif

#ifdef WITH_NAVIGATION
		ADD_MODULE(w_RTCMCast);
		ADD_MODULE(w_GPS);
		ADD_MODULE(w_GeoFence);
#endif

#if defined(WITH_SLAM)
		ADD_MODULE(w_SLAMBase);
#if defined(USE_GLIM)
		ADD_MODULE(w_GLIM);
#if defined(WITH_UNIVERSE)
		ADD_MODULE(w_WebGLIM);
#endif
#endif
#endif

#ifdef WITH_NET
		ADD_MODULE(w_HttpServer);
		ADD_MODULE(w_Uploader);
#endif

#ifdef WITH_PROTOCOL
		ADD_MODULE(w_SocketCAN);
		ADD_MODULE(w_USRCANET);
		ADD_MODULE(w_JSONBase);
		ADD_MODULE(w_JSONCmd);
#ifdef USE_MAVLINK
		ADD_MODULE(w_Mavlink);
#endif
		ADD_MODULE(w_SBus);
		ADD_MODULE(w_PWMIO);
		ADD_MODULE(w_ProtocolBase);
		ADD_MODULE(w_XBee);
#endif

#if defined(USE_LIBMODBUS) && (defined(WITH_PROTOCOL) || defined(WITH_ACTUATOR) || defined(WITH_IO))
		ADD_MODULE(w_Modbus);
#endif

#ifdef WITH_SOLVER
		ADD_MODULE(w_SATBase);
		ADD_MODULE(w_IsingBase);
#endif

#ifdef WITH_SENSOR
		ADD_MODULE(w_BenewakeTF);
		ADD_MODULE(w_TOFSense);
		ADD_MODULE(w_AFM711);
#ifdef USE_SPOR_SENSOR_SDK
		ADD_MODULE(w_SporSensor);
#endif
#ifdef USE_LIBMODBUS
		ADD_MODULE(w_LeddarVu);
#endif
#if defined(WITH_UNIVERSE)
		ADD_MODULE(w_Livox1);
		ADD_MODULE(w_Livox2);
		ADD_MODULE(w_E1R);
		ADD_MODULE(w_Airy);
#endif // 3D
#endif // sensor

#ifdef WITH_SWARM
		ADD_MODULE(w_SwarmBase);
		ADD_MODULE(w_SwarmCtrl);
#endif

#ifdef WITH_TOOLS
#ifdef USE_OPENCV
		ADD_MODULE(w_CamCalib);
#if defined(WITH_UNIVERSE) && defined(USE_OPEN3D)
		ADD_MODULE(w_LCAlign);
#endif
#endif // OpenCV
#endif // tools

#ifdef WITH_UI
#ifdef USE_OPENCV
		ADD_MODULE(w_OCVWindow);
#endif
#endif

#ifdef WITH_VISION
#ifdef USE_OPENCV
		ADD_MODULE(w_Camera);
		ADD_MODULE(w_HiKThermal);
		ADD_MODULE(w_Contrast);
		ADD_MODULE(w_Crop);
		ADD_MODULE(w_ColorConvert);
		ADD_MODULE(w_D2RGB);
		ADD_MODULE(w_Erode);
		ADD_MODULE(w_GStreamer);
		ADD_MODULE(w_HistEqualize);
		ADD_MODULE(w_Invert);
		ADD_MODULE(w_InRange);
		ADD_MODULE(w_ImgFile);
		ADD_MODULE(w_Mask);
		ADD_MODULE(w_Morphology);
		ADD_MODULE(w_Resize);
		ADD_MODULE(w_Remap);
		ADD_MODULE(w_Rotate);
		ADD_MODULE(w_Threshold);
		ADD_MODULE(w_Thermal2RGB);
		ADD_MODULE(w_VideoFile);
#ifdef USE_ORBBEC
		ADD_MODULE(w_Orbbec);
#endif
#ifdef USE_REALSENSE
		ADD_MODULE(w_RealSense);
#endif
#ifdef USE_SCEPTER_SDK
		ADD_MODULE(w_Scepter);
#endif
#ifdef USE_XDYNAMICS
		ADD_MODULE(w_XDynamics);
#endif

#endif // opencv
#endif // vision

		return nullptr;
	}

	template <typename T>
	w_ModuleBase *Modules::createInst(void)
	{
		T *pInst = new T();
		return pInst;
	}

}
