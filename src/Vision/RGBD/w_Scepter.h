// w_Scepter.h
// Created on: Feb 13, 2023
// Author: yankai

#ifndef OPENKAI_VISION_RGBD_W_SCEPTER_H
#define OPENKAI_VISION_RGBD_W_SCEPTER_H

#include "w_RGBDBase.h"

#include <Scepter_api.h>
#include <Scepter_Morph_api.h>
#include <map>
#include <vector>
#include <cstdint>
#include <mutex>
#include <string>

namespace kai
{
	struct ScCtrl
	{
		int m_tScan = 3000; // scan time
		int m_pixelFormat = SC_PIXEL_FORMAT_BGR_888;

		bool m_bAutoExposureToF = true;
		int m_tExposureToF = 4000;

		bool m_bAutoExposureRGB = true;
		int m_tExposureRGB = 4000;

		// SDK parameter order: threshold, enable.
		ScTimeFilterParams m_timeFilter = {1, true}; // [1, 6]
		ScConfidenceFilterParams m_confidenceFilter = {1, true}; // [1, 100]
		ScFlyingPixelFilterParams m_flyingPixelFilter = {5, true}; // [1, 16]

		bool m_bFillHole = false;
		bool m_bSpatialFilter = false;
		bool m_bHDR = false;

		// Application defaults; supported values depend on the camera model.
		int m_frameRate = 30;
		ScWorkMode m_workMode = SC_ACTIVE_MODE;
		uint8_t m_softwareTriggerFrameCount = 1; // [1, 10]
		ScInputSignalParamsForHWTrigger m_hwTrigger = {0, 0, 0};
		ScResolution m_resolutionToF = {640, 480};
		ScResolution m_resolutionRGB = {1280, 720};
		bool m_bTransformRGBToDepth = false;
		bool m_bTransformDepthToRGB = false;

		uint8_t m_irGMMGain = 50;
		ScIRGMMCorrectionParams m_irGMMCorrection = {1, false}; // threshold [1, 100], enable
		float m_gainRGB = 1.0f;
		int m_tAECMaxExposureRGB = 4000; // microseconds
		ScVector2u16 m_aecROIRGBOrigin = {0, 0};
		ScResolution m_aecROIRGBSize = {1280, 720};

		bool m_bWDR = true;
		// Only explicitly configured frame indices are stored; counts vary by device.
		std::map<uint8_t, int> m_tExposureHDR = {}; // microseconds
		std::map<uint8_t, int> m_tExposureWDR = {}; // microseconds

		bool m_bDHCP = false;
		string m_deviceIPAddr = "";
		string m_deviceSubnetMask = "";
		ScTimeSyncConfig m_timeSync = {0, {0}}; // 0: off, 1: NTP, 2: PTP
		string m_paramsJsonFile = "";
		PtrHotPlugStatusCallback m_hotPlugCallback = nullptr;
		const void *m_pHotPlugUserData = nullptr; // owned by the caller

		// Morph AI options are supported only by devices with an AI module.
		bool m_bAIModule = false;
		ScAIModuleMode m_aiWorkMode = AI_CONTINUOUS_RUN_MODE;
		std::map<uint32_t, std::vector<uint8_t>> m_aiParams = {};
		std::map<ScFrameType, bool> m_aiInputFrames = {};
		std::map<ScFrameType, bool> m_aiPreviewFrames = {};
	};

	class w_Scepter : public w_RGBDBase
	{
		friend struct ScepterColorTestAccess;

	public:
		w_Scepter();
		virtual ~w_Scepter() override;

		virtual bool loadConfig(void) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual bool saveConfig(bool bExport) override;

		virtual bool open(void) override;
		virtual void close(void) override;

		ScCtrl getCamCtrl(void);
		bool setCamCtrl(const ScCtrl &camCtrl);
		bool setToFexposureControlMode(bool bAuto);
		bool setToFexposureTime(int tExposure);
		bool setRGBExposureControlMode(bool bAuto);
		bool setRGBExposureTime(int tExposure);
		bool setTimeFilter(bool bON, int thr);
		bool setConfidenceFilter(bool bON, int thr);
		bool setFlyingPixelFilter(bool bON, int thr);
		bool setFillHole(bool bON);
		bool setSpatialFilter(bool bON);
		bool setHDR(bool bON);
		bool setFrameRate(int fps);
		bool setWorkMode(ScWorkMode mode);
		bool setSoftwareTriggerParameter(uint8_t frameCount);
		bool setInputSignalParamsForHWTrigger(uint32_t width, uint32_t interval, uint8_t polarity);
		bool setToFResolution(int width, int height);
		bool setColorResolution(int width, int height);
		bool setColorPixelFormat(ScPixelFormat pixelFormat);
		bool setTransformColorImgToDepthSensorEnabled(bool bON);
		bool setTransformDepthImgToColorSensorEnabled(bool bON);
		bool setIRGMMGain(uint8_t gain);
		bool setIRGMMCorrection(bool bON, int thr);
		bool setColorGain(float gain);
		bool setColorAECMaxExposureTime(int tExposure);
		bool setColorAECROI(uint16_t x, uint16_t y, uint16_t width, uint16_t height);
		bool setExposureTimeOfHDR(uint8_t frameIndex, int tExposure);
		bool setWDR(bool bON);
		bool setExposureTimeOfWDR(uint8_t frameIndex, int tExposure);
		bool setDeviceDHCPEnabled(bool bON);
		bool setDeviceIPAddr(const string &ipAddr);
		bool setDeviceSubnetMask(const string &mask);
		bool setRealTimeSyncConfig(const ScTimeSyncConfig &params);
		bool setParamsByJson(const string &filePath);
		bool setHotPlugStatusCallback(PtrHotPlugStatusCallback pCallback, const void *pUserData);
		bool setAIModuleEnabled(bool bON);
		bool setAIModuleWorkMode(ScAIModuleMode mode);
		bool setAIModuleParam(uint32_t paramID, const std::vector<uint8_t> &data);
		bool setAIModuleInputFrameTypeEnabled(ScFrameType frameType, bool bON);
		bool setAIModulePreviewFrameTypeEnabled(ScFrameType frameType, bool bON);

	protected:
		json configValues(void); // caller holds m_mutexScFrame
		json controlSchema(void);
		bool applyConfig(const json &patch, bool device, json &errors);
		void applyScControls(const ScCtrl &requested, const json &changed, bool all, json &errors);
		bool updateScRGBD(void);

	private:
		std::unique_lock<std::recursive_mutex> lockScForWork(void);
		void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Scepter *>(pInstance))->update();
			return nullptr;
		}

		void updatePCL(void);
		void clearScFrames(void); // caller holds m_mutexScFrame
		void updateTPP(void);

		static void *getTPP(void *pInstance)
		{
			(static_cast<w_Scepter *>(pInstance))->updateTPP();
			return nullptr;
		}

	protected:
		// The capture thread converts depth while holding the SDK lock. The PCL
		// worker consumes owned snapshots without waiting for the next SDK capture.
		std::mutex m_scAdmission;
		std::recursive_mutex m_mutexScFrame;
		bool m_bScInitialized = false;
		int m_pclStride = 1; // Sample every Nth depth pixel in both axes; 1 keeps all points.
		// Bounded reuse of aligned color; 0 requires the same capture.
		int m_pclColorMaxAgeMs = 1000;
		uint32_t m_nDevice = 0;
		ScDeviceInfo *m_pScDevListInfo = nullptr;
		ScDeviceHandle m_scDevHandle = 0;
		ScSensorIntrinsicParameters m_scCamParams;
		ScCtrl m_scCtrl;
		uint64_t m_tFrameInterval = 0; // minimal interval between frame reading

		struct ScPCLFrame
		{
			vector<ScVector3f> m_points;
			int m_width = 0;
			int m_height = 0;
			int m_stride = 1;
			float m_scale = 0.001f;
			bool m_bColor = false;
			int m_colorMaxAgeMs = 1000;
			uint64_t m_tStamp = 0;
			uint64_t m_tDevice = 0;
		};

		// Lock order, when both are needed: m_mutexScFrame then m_mutexPCL.
		std::mutex m_mutexPCL;
		ScPCLFrame m_pclFrame;
		bool m_bPCLFrame = false;
		Mat m_colorPCL;
		uint64_t m_tColorPCL = 0;
		uint64_t m_tColorDevice = 0;
	};

}
#endif
