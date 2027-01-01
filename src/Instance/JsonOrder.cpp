#include "JsonOrder.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace kai
{
	namespace
	{
		using nlohmann::json;
		using std::string;

		struct Owner
		{
			const char *m_name;
		};

		struct Field
		{
			const char *m_key;
			const char *m_weight;
			std::initializer_list<Owner> m_owners;

			static bool precedes(const Field &field, const string &key)
			{
				return key.compare(field.m_key) > 0;
			}
		};

		// The public order was lexical. Keep the exact weights so unknown fields still
		// interleave correctly. Only the first column is a key. The second is compared
		// only, never looked up in a document or emitted. Keep sorted by canonical key.
		constexpr Field kFields[] = {
			{"bIMUOutput", "bIMUoutput", {{"sensor"}, {"w_Airy"}}},
			{"bIMUPreview", "bIMUpreview",
			 {{"sensor"}, {"w_Airy"}, {"w_Livox1"}, {"w_Livox2"}, {"w_RealSense"}}},
			{"bIMUStab", "bIMUstab", {{"sensor"}, {"w_Livox1"}, {"w_Livox2"}}},
			{"bPCLRGB", "bPCLrgb",
			 {{"sensor"}, {"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"},
			  {"w_Scepter"}, {"w_XDynamics"}, {"w_YOLO26DepthEstONNX"}}},
			{"c", "C", {{"filters"}}},
			{"d", "D", {{"PID"}}},
			{"dSdnLev", "DsdnLev", {{"w_XDynamics"}}},
			{"dSdnMethod", "DsdnMethod", {{"w_XDynamics"}}},
			{"dTdnLev", "DtdnLev", {{"w_XDynamics"}}},
			{"dTdnMethod", "DtdnMethod", {{"w_XDynamics"}}},
			{"d_BBoxStreamIn", "BBoxStreamIn",
			 {{"w_APMavFollow"}, {"w_APMavLand"}, {"w_OCVWindow"}}},
			{"d_BBoxStreamOut", "BBoxStreamOut",
			 {{"_YOLOv8"}, {"w_ArUco"}, {"w_Contour"}, {"w_DetectorBase"},
			  {"w_SingleTracker"}, {"w_TrackerBase"}, {"w_YOLO26DetectONNX"}}},
			{"d_BBoxStreamTrackIn", "BBoxStreamTrackIn",
			 {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"d_BytePacketStreamIn", "BytePacketStreamIn",
			 {{"_PCui"}, {"w_APMavRTCM"}, {"w_BenewakeTF"}, {"w_DDSM"}, {"w_GPS"},
			  {"w_IOBase"}, {"w_JSONBase"}, {"w_JSONCmd"}, {"w_Mavlink"}, {"w_PCRecv"},
			  {"w_PWMIO"}, {"w_ProtocolBase"}, {"w_RTCMCast"}, {"w_SBus"}, {"w_SerialPort"},
			  {"w_TCPClient"}, {"w_TOFSense"}, {"w_UDP"}, {"w_USRCANET"}, {"w_WebSocket"},
			  {"w_WebSocketServer"}, {"w_XBee"}}},
			{"d_BytePacketStreamOut", "BytePacketStreamOut",
			 {{"_PCui"}, {"w_APMavRTCM"}, {"w_DDSM"}, {"w_IOBase"}, {"w_JSONBase"},
			  {"w_JSONCmd"}, {"w_Mavlink"}, {"w_PCSend"}, {"w_PWMIO"}, {"w_ProtocolBase"},
			  {"w_RTCMCast"}, {"w_SBus"}, {"w_SerialPort"}, {"w_TCPClient"}, {"w_UDP"},
			  {"w_USRCANET"}, {"w_WebSocket"}, {"w_WebSocketServer"}, {"w_XBee"}}},
			{"d_CANFrameStreamIn", "CANframeStreamIn",
			 {{"w_AFM711"}, {"w_SocketCAN"}, {"w_USRCANET"}}},
			{"d_CANFrameStreamOut", "CANframeStreamOut",
			 {{"w_AFM711"}, {"w_SocketCAN"}, {"w_USRCANET"}}},
			{"d_IMUStreamIn", "IMUstreamIn", {{"w_GLIM"}, {"w_SLAMBase"}}},
			{"d_IMUStreamOut", "IMUstreamOut",
			 {{"w_Airy"}, {"w_D2RGB"}, {"w_Livox1"}, {"w_Livox2"}, {"w_Orbbec"},
			  {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"}, {"w_XDynamics"}}},
			{"d_LineFrameIn", "LineFrameIn", {{"vGeometry"}}},
			{"d_MavlinkStreamIn", "MavlinkStream",
			 {{"w_APMavBase"}, {"w_APMavCopter"}, {"w_APMavRover"}, {"w_WebMavlinkStream"}}},
			{"d_MavlinkStreamOut", "MavlinkStream", {{"w_APMavRTCM"}, {"w_Mavlink"}}},
			{"d_PCLFrameIn", "PCLframeIn",
			 {{"_PCtransform"}, {"vGeometry"}, {"w_APMavLand"}, {"w_GLIM"}, {"w_LCAlign"},
			  {"w_PCRegistCol"}, {"w_PCSend"}, {"w_SLAMBase"}}},
			{"d_PCLFrameOut", "PCLframeOut",
			 {{"_PCtransform"}, {"w_BenewakeTF"}, {"w_D2RGB"}, {"w_GLIM"}, {"w_LCAlign"},
			  {"w_LeddarVu"}, {"w_Orbbec"}, {"w_PCLFile"}, {"w_PCMerge"}, {"w_PCRecv"},
			  {"w_PCRegistCol"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_SporSensor"}, {"w_TOFSense"}, {"w_XDynamics"}, {"w_YOLO26DepthEstONNX"}}},
			{"d_PCLFrameSourceIn", "PCLframeSrcIn",
			 {{"w_PCRegistGlobal"}, {"w_PCRegistICP"}}},
			{"d_PCLFrameTargetIn", "PCLframeTgtIn",
			 {{"w_PCRegistGlobal"}, {"w_PCRegistICP"}}},
			{"d_PCLFrameVectorIn", "vPCLframesIn", {{"w_OctreeGridPCL"}, {"w_PCMerge"}}},
			{"d_PCLMapIn", "PCLmapIn", {{"w_WebGLIM"}}},
			{"d_PCLMapOut", "PCLmapOut", {{"w_GLIM"}}},
			{"d_PCLStreamOut", "PCLstreamOut",
			 {{"w_Airy"}, {"w_E1R"}, {"w_Livox1"}, {"w_Livox2"}}},
			{"d_RGBDFrameAlignedToDepthOut", "RGBDtDframeOut",
			 {{"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_XDynamics"}}},
			{"d_RGBDFrameAlignedToRGBOut", "RGBDtRGBframeOut",
			 {{"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_XDynamics"}}},
			{"d_RGBDFrameOut", "RGBDframeOut",
			 {{"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_XDynamics"}, {"w_YOLO26DepthEstONNX"}}},
			{"d_RGBFrameDepthIn", "DframeIn", {{"w_D2RGB"}}},
			{"d_RGBFrameDepthOut", "DframeOut",
			 {{"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_XDynamics"}, {"w_YOLO26DepthEstONNX"}}},
			{"d_RGBFrameIROut", "IRframeOut",
			 {{"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Scepter"},
			  {"w_XDynamics"}}},
			{"d_RGBFrameIn", "RGBframeIn",
			 {{"w_ArUco"}, {"w_ColorConvert"}, {"w_Contour"}, {"w_Contrast"}, {"w_Crop"},
			  {"w_DetectorBase"}, {"w_Erode"}, {"w_HistEqualize"}, {"w_InRange"},
			  {"w_Invert"}, {"w_LCAlign"}, {"w_Mask"}, {"w_Morphology"}, {"w_OCVWindow"},
			  {"w_Remap"}, {"w_Resize"}, {"w_Rotate"}, {"w_SingleTracker"}, {"w_Thermal2RGB"},
			  {"w_Threshold"}, {"w_TrackerBase"}, {"w_YOLO26DepthEstONNX"},
			  {"w_YOLO26DetectONNX"}}},
			{"d_RGBFrameMaskIn", "RGBframeMaskIn", {{"w_Mask"}}},
			{"d_RGBFrameOut", "RGBframeOut",
			 {{"w_Camera"}, {"w_ColorConvert"}, {"w_Contrast"}, {"w_Crop"}, {"w_D2RGB"},
			  {"w_Erode"}, {"w_GStreamer"}, {"w_HiKThermal"}, {"w_HistEqualize"},
			  {"w_ImgFile"}, {"w_InRange"}, {"w_Invert"}, {"w_Mask"}, {"w_Morphology"},
			  {"w_Orbbec"}, {"w_RGBBase"}, {"w_RGBDBase"}, {"w_RealSense"}, {"w_Remap"},
			  {"w_Resize"}, {"w_Rotate"}, {"w_Scepter"}, {"w_Thermal2RGB"}, {"w_Threshold"},
			  {"w_VideoFile"}, {"w_XDynamics"}}},
			{"d_RadarObjStreamOut", "RadarObjStreamOut", {{"w_AFM711"}}},
			{"devFPSD", "devFPSd",
			 {{"sensor"}, {"w_D2RGB"}, {"w_Orbbec"}, {"w_RGBDBase"}, {"w_RealSense"},
			  {"w_Scepter"}, {"w_XDynamics"}}},
			{"deviceDIFOPIP", "deviceDIFOPip", {{"sensor"}}},
			{"deviceDIFOPLocalPort", "deviceDIFOPlocalPort", {{"sensor"}}},
			{"deviceDIFOPPort", "deviceDIFOPport", {{"sensor"}}},
			{"deviceFOVEnd", "deviceFOVend", {{"sensor"}}},
			{"deviceFOVStart", "deviceFOVstart", {{"sensor"}}},
			{"deviceIMUCalibrationValid", "deviceIMUcalibrationValid", {{"sensor"}}},
			{"deviceIMUQuaternion", "deviceIMUquaternion", {{"sensor"}}},
			{"deviceIMUTranslation", "deviceIMUtranslation", {{"sensor"}}},
			{"deviceMSOPIP", "deviceMSOPip", {{"sensor"}}},
			{"deviceMSOPLocalPort", "deviceMSOPlocalPort", {{"sensor"}}},
			{"deviceMSOPPort", "deviceMSOPport", {{"sensor"}}},
			{"devicePHYMode", "devicePHYmode", {{"sensor"}}},
			{"fps", "FPS", {{"w_Thread"}}},
			{"gSdnLev", "GsdnLev", {{"w_XDynamics"}}},
			{"gSdnMethod", "GsdnMethod", {{"w_XDynamics"}}},
			{"gTdnLev", "GtdnLev", {{"w_XDynamics"}}},
			{"gTdnMethod", "GtdnMethod", {{"w_XDynamics"}}},
			{"i", "I", {{"PID"}}},
			{"iMax", "Imax", {{"PID"}}},
			{"iRCModeChan", "iRCmodeChan", {{"w_APMavRcChannel"}}},
			{"iRCServo", "iRCservo", {{"w_APRoverLiDAR"}}},
			{"iRCSteer", "iRCsteer", {{"w_APRoverLiDAR"}}},
			{"iRCStickH", "iRCstickH", {{"w_APMavRcChannel"}}},
			{"iRCStickV", "iRCstickV", {{"w_APMavRcChannel"}}},
			{"iRCThrottle", "iRCthrottle", {{"w_APRoverLiDAR"}}},
			{"id", "ID",
			 {{"actuator"}, {"rtcmMsg"}, {"w_ActuatorBase"}, {"w_DDSM"}, {"w_FTServo"},
			  {"w_HYMCURS485"}, {"w_IAI"}, {"w_OrientalMotor"}, {"w_XArm"}, {"w_ZDMotor"},
			  {"w_ZLAC8015"}, {"w_ZLAC8015D"}}},
			{"lastDIFOPAgeMs", "lastDIFOPageMs", {{"status"}}},
			{"lastIMUAgeMs", "lastIMUageMs", {{"status"}}},
			{"lastMSOPAgeMs", "lastMSOPageMs", {{"status"}}},
			{"lvxIMUDataEn", "lvxIMUdataEn", {{"sensor"}, {"w_Livox1"}, {"w_Livox2"}}},
			{"lvxPCLDataType", "lvxPCLdataType", {{"sensor"}, {"w_Livox2"}}},
			{"maxIMUGapNs", "maxIMUgapNs", {{"status"}}},
			{"maxNNFPFH", "maxNNfpfh", {{"w_PCRegistGlobal"}}},
			{"maxNNNormal", "maxNNnormal", {{"w_PCRegistCol"}, {"w_PCRegistGlobal"}}},
			{"nPCLStep", "nPCLstep", {{"w_YOLO26DepthEstONNX"}}},
			{"p", "P", {{"PID"}}},
			{"pidAlt", "PIDalt", {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"pidPitch", "PIDpitch", {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"pidRoll", "PIDroll", {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"pidYaw", "PIDyaw", {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"rtcmMsg", "RTCMmsg", {{"w_APMavRTCM"}, {"w_RTCMCast"}}},
			{"sn", "SN", {{"sensor"}, {"w_HiKThermal"}, {"w_Orbbec"}, {"w_RealSense"}}},
			{"vBase", "vBASE", {{"w_Console"}, {"w_JSONCmd"}, {"w_OCVWindow"}}},
			{"vDSRange", "vDSrange", {{"w_APMavLand"}}},
			{"vRCModeDiv", "vRCmodeDiv", {{"w_APMavRcChannel"}}},
			{"w_APMavBase", "APmavlink_base", {{"w_APMavDepthVision"}}},
			{"w_APMavBase", "_APmav_base",
			 {{"w_APMavFollow"}, {"w_APMavLand"}, {"w_APMavMission"}, {"w_APMavMove"},
			  {"w_APMavRcChannel"}, {"w_APMavRelay"}, {"w_APMavServo"},
			  {"w_APMavVisionEstimate"}, {"w_APRoverLiDAR"}, {"w_GeoFence"}}},
			{"w_ActuatorBase", "_ActuatorBase",
			 {{"motors"}, {"w_ActuatorBase"}, {"w_DDSM"}, {"w_FTServo"}, {"w_HYMCURS485"},
			  {"w_IAI"}, {"w_OrientalMotor"}, {"w_XArm"}, {"w_ZDMotor"}, {"w_ZLAC8015"},
			  {"w_ZLAC8015D"}}},
			{"w_Console", "_Console",
			 {{"_PCtransform"}, {"_PCui"}, {"_PCviewer"}, {"_RealSensePC"}, {"w_Camera"},
			  {"w_LeddarVu"}, {"w_OrientalMotor"}, {"w_PCDownSample"}, {"w_PCLFile"},
			  {"w_PCRecv"}, {"w_PCRegistGlobal"}, {"w_PCRegistICP"}, {"w_PCSend"}, {"w_UDP"},
			  {"w_XArm"}}},
			{"w_GeoFence", "_GeoFence", {{"w_APRoverLiDAR"}}},
			{"w_JSONBase", "_JSONbase", {{"w_GeoFence"}}},
			{"w_Modbus", "_Modbus",
			 {{"w_ADIOEBYTE"}, {"w_HYMCURS485"}, {"w_IAI"}, {"w_OrientalMotor"},
			  {"w_ZDMotor"}, {"w_ZLAC8015"}, {"w_ZLAC8015D"}}},
			{"w_NavBase", "_NavBase", {{"w_APMavVisionEstimate"}}},
			{"w_OctreeGridPCL", "_OctreeGridPCL",
			 {{"w_APRoverLiDAR"}, {"w_SelectableOctGridPCL"}}},
			{"w_RGBBase", "_RGBbase", {{"_YOLOv8"}, {"w_LeddarVu"}}},
			{"w_RGBDBase", "_RGBDbase", {{"_D2G"}, {"_DepthShow"}, {"w_APMavDepthVision"}}},
			{"w_SelectableOctGridPCL", "_SelectableOctGridPCL", {{"vSelectableOctGrid"}}},
			{"w_SerialPort", "_SerialPort", {{"w_DDSM"}}},
			{"w_TrackerBase", "_TrackerBase", {{"w_APMavFollow"}, {"w_APMavLand"}}},
			{"w_TransformRigid", "_TransformRigid",
			 {{"w_APMavBase"}, {"w_APMavCopter"}, {"w_APMavRover"}, {"w_ActuatorBase"},
			  {"w_Airy"}, {"w_ApDrive"}, {"w_AutopilotBase"}, {"w_D2RGB"}, {"w_DDSM"},
			  {"w_E1R"}, {"w_FTServo"}, {"w_GLIM"}, {"w_HYMCURS485"}, {"w_IAI"},
			  {"w_LCAlign"}, {"w_Livox1"}, {"w_Livox2"}, {"w_NavBase"}, {"w_Orbbec"},
			  {"w_OrientalMotor"}, {"w_PCCrop"}, {"w_PCDownSample"}, {"w_PCLFile"},
			  {"w_PCMerge"}, {"w_PCRecv"}, {"w_PCRegistCol"}, {"w_PCRemove"}, {"w_PCSend"},
			  {"w_RGBDBase"}, {"w_RealSense"}, {"w_SLAMBase"}, {"w_Scepter"}, {"w_XArm"},
			  {"w_XDynamics"}, {"w_ZDMotor"}, {"w_ZLAC8015"}, {"w_ZLAC8015D"}}},
			{"w_TransformRigidChildren", "_TransformRigidChildren", {{"w_TransformRigid"}}},
			{"w_TransformRigidParent", "_TransformRigidParent", {{"w_TransformRigid"}}},
		};

		string weight(const string &owner, const string &key)
		{
			const auto *end = std::end(kFields);
			auto it = std::lower_bound(std::begin(kFields), end, key, Field::precedes);
			for (; it != end && key == it->m_key; ++it)
			{
				for (const auto &type : it->m_owners)
				{
					if (owner == type.m_name)
					{
						return it->m_weight;
					}
				}
			}
			return key;
		}

		enum class Kind
		{
			Value,
			Launch,
			Instance,
			Entries,
			Settings,
			ActuatorReply,
			SensorReply,
			ReplyFields
		};

		struct Scope
		{
			Kind m_kind = Kind::Value;
			string m_owner;
			const json *m_pConfig = nullptr;
		};

		const json *field(const json &node, const string &key)
		{
			const auto it = node.find(key);
			return it == node.end() ? nullptr : &it.value();
		}

		Scope instance(const json &node)
		{
			const auto *pType = field(node, "class");
			if (!pType || !pType->is_string())
			{
				return {};
			}
			const string owner = pType->get<string>();

			// Restrict even common thread fields to known configuration owners.
			// The shipped examples also contain disabled and unregistered classes.
			static constexpr const char *kOwners[] = {
			    "PID", "_D2G", "_DepthShow", "_PCtransform", "_PCui", "_PCviewer", "_RealSensePC",
			    "_YOLOv8", "d_PCLFrame", "w_ADIOBase", "w_ADIOEBYTE", "w_AFM711", "w_APMavBase",
			    "w_APMavCopter", "w_APMavDepthVision", "w_APMavFollow", "w_APMavLand",
			    "w_APMavMission", "w_APMavMove", "w_APMavRTCM", "w_APMavRcChannel", "w_APMavRelay",
			    "w_APMavRover", "w_APMavServo", "w_APMavVisionEstimate", "w_APRoverLiDAR",
			    "w_ActuatorBase", "w_Airy", "w_ApDrive", "w_ArUco", "w_AutopilotBase",
			    "w_BenewakeTF", "w_CamCalib", "w_Camera", "w_ColorConvert", "w_Console",
			    "w_Contour", "w_Contrast", "w_Crop", "w_D2RGB", "w_DDSM", "w_DetectorBase", "w_E1R",
			    "w_Erode", "w_FTServo", "w_FileBase", "w_GLIM", "w_GPS", "w_GStreamer",
			    "w_GeoFence", "w_GeometryViewerBase", "w_HYMCURS485", "w_HiKThermal",
			    "w_HistEqualize", "w_HttpServer", "w_IAI", "w_IOBase", "w_ImGuiSelectableOctGrid",
			    "w_ImgFile", "w_InRange", "w_Invert", "w_IsingBase", "w_JSONBase", "w_JSONCmd",
			    "w_LCAlign", "w_LeddarVu", "w_Livox1", "w_Livox2", "w_Mask", "w_Mavlink",
			    "w_Modbus", "w_ModuleBase", "w_Morphology", "w_NavBase", "w_OCVWindow",
			    "w_OctreeGridBase", "w_OctreeGridPCL", "w_Orbbec", "w_OrientalMotor", "w_PCCrop",
			    "w_PCDownSample", "w_PCLFile", "w_PCMerge", "w_PCRecv", "w_PCRegistCol",
			    "w_PCRegistGlobal", "w_PCRegistICP", "w_PCRemove", "w_PCSend", "w_PWMIO",
			    "w_ProtocolBase", "w_RGBBase", "w_RGBDBase", "w_RTCMCast", "w_RealSense", "w_Remap",
			    "w_Resize", "w_Rotate", "w_SATBase", "w_SBus", "w_SLAMBase", "w_Scepter",
			    "w_SelectableOctGridPCL", "w_SerialPort", "w_SingleTracker", "w_SocketCAN",
			    "w_SporSensor", "w_SwarmBase", "w_SwarmCtrl", "w_TCPClient", "w_TCPServer",
			    "w_TOFSense", "w_Thermal2RGB", "w_Thread", "w_Threshold", "w_TrackerBase",
			    "w_TransformRigid", "w_UDP", "w_USRCANET", "w_Uploader", "w_VideoFile", "w_WebGLIM",
			    "w_WebGeometry", "w_WebMavlinkStream", "w_WebSelectableOctGrid", "w_WebSocket",
			    "w_WebSocketServer", "w_XArm", "w_XBee", "w_XDynamics", "w_YOLO26DepthEstONNX",
			    "w_YOLO26DetectONNX", "w_ZDMotor", "w_ZLAC8015", "w_ZLAC8015D"};
			for (const char *candidate : kOwners)
			{
				if (owner == candidate)
				{
					return {Kind::Instance, owner};
				}
			}
			return {};
		}

		bool ownsThread(const string &owner, const string &key)
		{
			if (key == "thread")
			{
				return owner != "PID" && owner != "w_Thread";
			}
			if (key == "threadUI")
			{
				return owner == "w_ImGuiSelectableOctGrid";
			}
			if (key == "threadPP")
			{
				return owner == "w_Orbbec" || owner == "w_RealSense" || owner == "w_Scepter" ||
				       owner == "w_YOLO26DepthEstONNX";
			}
			if (key != "threadR")
			{
				return false;
			}
			static constexpr const char *kReaders[] = {
			    "w_APMavRTCM", "w_DDSM", "w_IOBase", "w_JSONBase", "w_JSONCmd", "w_Mavlink",
			    "w_PWMIO", "w_ProtocolBase", "w_RTCMCast", "w_SBus", "w_SerialPort", "w_SocketCAN",
			    "w_TCPClient", "w_UDP", "w_USRCANET", "w_WebSocket", "w_WebSocketServer", "w_XBee"};
			for (const char *reader : kReaders)
			{
				if (owner == reader)
				{
					return true;
				}
			}
			return false;
		}

		// Keep prefix scans and output on string operations already used by the
		// library. Other overloads can introduce new dynamic imports.
		string::size_type keyStart(const string &name)
		{
			string::size_type start = 0;
			while (start < name.size() && name[start] == '/')
			{
				++start;
			}
			return start;
		}

		Scope embedded(const string &owner, const string &name)
		{
			const auto start = keyStart(name);
			if (start == name.size())
			{
				return {};
			}
			const string key = name.substr(start);
			if (ownsThread(owner, key))
			{
				return {Kind::Settings, "w_Thread"};
			}

			// Preserve the names and positions of entries, ordering only their members.
			const bool grid = owner == "w_ImGuiSelectableOctGrid" ||
			                  owner == "w_WebSelectableOctGrid";
			if ((key == "rtcmMsg" && (owner == "w_RTCMCast" || owner == "w_APMavRTCM")) ||
			    (key == "filters" && owner == "w_Threshold") ||
			    (key == "motors" && owner == "w_ApDrive") ||
			    (key == "vGeometry" && (grid || owner == "w_WebGeometry")) ||
			    (key == "vSelectableOctGrid" && grid))
			{
				return {Kind::Entries, key};
			}
			return {};
		}

		Scope childScope(const Scope &parent, const string &key, const json &value)
		{
			switch (parent.m_kind)
			{
			case Kind::Launch:
				return instance(value);
			case Kind::Instance:
				return embedded(parent.m_owner, key);
			case Kind::Entries:
				return {Kind::Settings, parent.m_owner};
			case Kind::ActuatorReply:
				if (key == "config" || key == "status")
				{
					return {Kind::ReplyFields, "actuator"};
				}
				break;
			case Kind::SensorReply:
				if (key == "status")
				{
					return {Kind::ReplyFields, "status"};
				}
				if (parent.m_pConfig && (key == "config" || key == "schema" || key == "errors"))
				{
					return {Kind::ReplyFields, "sensor", parent.m_pConfig};
				}
				break;
			default:
				break;
			}
			return {};
		}

		string fieldWeight(const Scope &scope, const string &name)
		{
			if (scope.m_kind == Kind::ReplyFields)
			{
				if (scope.m_pConfig && !field(*scope.m_pConfig, name))
				{
					return name;
				}
				return weight(scope.m_owner, name);
			}
			if (scope.m_kind != Kind::Instance && scope.m_kind != Kind::Settings)
			{
				return name;
			}

			// Disabled settings keep every slash, including repeated prefixes.
			const auto start = keyStart(name);
			if (start == name.size())
			{
				return name;
			}
			if (start == 0)
			{
				return weight(scope.m_owner, name);
			}
			return name.substr(0, start) + weight(scope.m_owner, name.substr(start));
		}

		struct Member
		{
			const string *m_pKey;
			const json *m_pValue;
			string m_weight;

			static bool precedes(const Member &left, const Member &right)
			{
				if (left.m_weight != right.m_weight)
				{
					return left.m_weight < right.m_weight;
				}
				return *left.m_pKey < *right.m_pKey;
			}
		};

		// Borrow the original members. Even equal weights must retain both fields.
		std::vector<Member> members(const json &node, const Scope &scope, bool &moved)
		{
			std::vector<Member> result;
			result.reserve(node.size());
			for (auto it = node.begin(); it != node.end(); ++it)
			{
				Member entry{&it.key(), &it.value(), fieldWeight(scope, it.key())};
				if (result.empty() || !Member::precedes(entry, result.back()))
				{
					result.push_back(std::move(entry));
					continue;
				}
				moved = true;
				const auto place =
				    std::lower_bound(result.begin(), result.end(), entry, Member::precedes);
				result.insert(place, std::move(entry));
			}
			return result;
		}

		// Delegate keys, values and opaque subtrees to json::dump. Only separators
		// and nesting around ordered members are written here.
		struct Writer
		{
			explicit Writer(int indent)
			    : m_indent(indent), m_step(indent >= 0 ? static_cast<unsigned>(indent) : 0)
			{
			}

			void line(unsigned depth)
			{
				if (m_indent < 0)
				{
					return;
				}

				m_text += '\n';
				for (unsigned column = 0; column < depth; ++column)
				{
					m_text += ' ';
				}
			}

			void separator(bool &first, unsigned depth)
			{
				if (!first)
				{
					m_text += ',';
				}
				first = false;
				line(depth);
			}

			void appendValue(const json &node, unsigned depth)
			{
				const auto text = dumpJsonValue(node, m_indent);
				if (depth == 0)
				{
					m_text += text;
					return;
				}

				// Newlines in strings are escaped. Actual line breaks are indentation.
				const string newline = "\n";
				string::size_type start = 0;
				auto end = text.find(newline);
				while (end != string::npos)
				{
					m_text.append(text.data() + start, end - start);
					line(depth);
					start = end + 1;
					end = text.find(newline, start);
				}
				m_text.append(text.data() + start, text.size() - start);
			}

			void entries(const json &node, const Scope &scope, unsigned depth)
			{
				m_text += '[';
				bool first = true;
				for (const auto &item : node)
				{
					separator(first, depth + m_step);
					append(item, {Kind::Settings, scope.m_owner}, depth + m_step);
				}
				line(depth);
				m_text += ']';
			}

			void append(const json &node, const Scope &scope, unsigned depth)
			{
				if (node.size() > 0 && scope.m_kind == Kind::Entries && node.is_array())
				{
					entries(node, scope, depth);
					return;
				}
				if (scope.m_kind == Kind::Value || !node.is_object() || node.size() == 0)
				{
					appendValue(node, depth);
					return;
				}

				bool moved = false;
				const auto fields = members(node, scope, moved);
				if (!moved && (scope.m_kind == Kind::Settings || scope.m_kind == Kind::ReplyFields))
				{
					appendValue(node, depth);
					return;
				}

				m_text += '{';
				bool first = true;
				for (const auto &field : fields)
				{
					separator(first, depth + m_step);
					const auto &key = *field.m_pKey;
					const auto &value = *field.m_pValue;
					m_text += dumpJsonValue(key, -1);
					m_text += m_indent >= 0 ? ": " : ":";
					append(value, childScope(scope, key, value), depth + m_step);
				}
				line(depth);
				m_text += '}';
			}

			string m_text;
			const int m_indent;
			const unsigned m_step;
		};

		string dump(const json &node, const Scope &scope, int indent = -1)
		{
			Writer output(indent);
			output.append(node, scope, 0);
			return std::move(output.m_text);
		}
	}

	// Only module families that send ordered replies need thread-local state.
#if (defined(WITH_PROTOCOL) && (defined(WITH_ACTUATOR) || defined(WITH_AUTOPILOT))) || \
    (defined(WITH_SENSOR) && defined(WITH_UNIVERSE)) || defined(WITH_VISION) || defined(WITH_SLAM)
	// Keep every access in this translation unit so senders need no TLS flags.
	thread_local const JsonOrder *JsonOrder::m_pActiveReply = nullptr;

	JsonOrder::JsonOrder(const json &message, Reply reply)
	    : m_message(message), m_reply(reply), m_pPrevious(m_pActiveReply)
	{
		m_pActiveReply = this;
	}

	JsonOrder::~JsonOrder()
	{
		m_pActiveReply = m_pPrevious;
	}

	std::string JsonOrder::dumpReply(const json &message)
	{
		if (!m_pActiveReply || &m_pActiveReply->m_message != &message)
		{
			return dumpJsonValue(message, -1);
		}
		if (m_pActiveReply->m_reply == Reply::Actuator)
		{
			return dump(message, {Kind::ActuatorReply, ""});
		}

		// GLIM owns the status reply. Its SDK configuration has independent keys.
		const auto *pConfig =
		    m_pActiveReply->m_reply == Reply::Sensor ? field(message, "config") : nullptr;
		return dump(message, {Kind::SensorReply, "", pConfig});
	}
#else
	std::string JsonOrder::dumpReply(const json &message)
	{
		return dumpJsonValue(message, -1);
	}
#endif

	std::string JsonOrder::dumpConfig(const json &document, int indent)
	{
		const auto *pType = field(document, "class");
		if (pType && pType->is_string())
		{
			return dump(document, instance(document), indent);
		}
		return dump(document, {Kind::Launch, ""}, indent);
	}

	std::string JsonOrder::dumpErrors(const json &errors, const string &owner)
	{
		return dump(errors, {Kind::ReplyFields, owner});
	}

	bool JsonOrder::actuatorIdFirst(const json &patch)
	{
		return field(patch, "id") && weight("actuator", "id") < patch.begin().key();
	}
}
