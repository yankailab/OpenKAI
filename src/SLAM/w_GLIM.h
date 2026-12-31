// w_GLIM.h
// Created on: Nov 12, 2024
// Author: yankai

#ifndef OPENKAI_SLAM_W_GLIM_H
#define OPENKAI_SLAM_W_GLIM_H

#include "w_SLAMBase.h"
#include "../DataObject/d_PCLMap.h"

#include <array>
#include <deque>
#include <map>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace glim
{
	class CloudPreprocessor;
	class OdometryEstimationBase;
	class SubMappingBase;
	class GlobalMappingBase;
	struct RawPoints;
	struct EstimationFrame;
	struct SubMap;
}

namespace kai
{
	class w_GLIM : public w_SLAMBase
	{
	public:
		w_GLIM();
		~w_GLIM() override;
		bool loadConfig(void) override;
		bool link(InstanceMgr *pM) override;
		void jsonCmd(const json &request, void *pJSONBase) override;
		json status(void);
		bool saveConfig(bool bExport) override;
		bool savePointCloud(const string &path, size_t &count, string &error);

		// Stop tracking first. The finished map survives stopTracking().
		bool saveMap(const string &path);

	protected:
		bool startSLAM(void) override;
		void stopSLAM(void) override;
		void resetSLAM(void) override;
		void updateSLAM(void) override;
		bool validInputPoint(const GEOMETRY_POINT &point) const override;

	private:
		void
		insertMappingFrames(const vector<std::shared_ptr<const glim::EstimationFrame>> &frames);
		void collectSubmaps(void);
		void insertSubmap(const std::shared_ptr<glim::SubMap> &submap);
		void publishMap(bool force = false);
		Isometry3d mapCorrection() const;
		json parameterDefaults() const;
		json validatedParameters(const json &values) const;
		void applyParameters(const json &values);
		void refreshSubmapPoses();
		void collectMapPoints(vector<GEOMETRY_POINT> &points, size_t limit, bool includeLive,
		                      uint64_t tStamp);

		string m_configPath;
		bool m_bMapping = true;
		bool m_bRequiresIMU = true;
		bool m_bGlobalShutter = true;
		bool m_bPublishLiveMap = false;
		bool m_mapDirty = false;
		json m_parameters;
		string m_exportPath = "data/glim";
		int m_nMinPoints = 100;
		double m_distanceNear = 0.0;
		double m_distanceFar = 0.0;
		std::unique_ptr<glim::CloudPreprocessor> m_preprocessor;
		std::shared_ptr<glim::OdometryEstimationBase> m_odometry;
		std::shared_ptr<glim::SubMappingBase> m_subMapping;
		std::shared_ptr<glim::GlobalMappingBase> m_globalMapping;
		std::shared_ptr<glim::RawPoints> m_pendingFrame;
		uint64_t m_pendingFrameEndNs = 0;
		d_PCLFrame *m_pGlobalMapout = nullptr;
		d_PCLMap *m_pSubmapStreamout = nullptr;
		vector<std::shared_ptr<glim::SubMap>> m_submaps;
		uint64_t m_session = 0;
		uint64_t m_tSubmapUpdated = 0;
		vector<GEOMETRY_POINT> m_vInputPoints;
		size_t m_submapPoints = 0;

		struct LiveFrame
		{
			std::shared_ptr<glim::EstimationFrame> m_preview;
			std::weak_ptr<const glim::EstimationFrame> m_source;
		};

		std::deque<LiveFrame> m_liveFrames;
		// IMU-free backends may not return their active smoothing window on Stop.
		// Keep the actual frames until mapping consumes them, independent of previews.
		std::map<long, std::shared_ptr<const glim::EstimationFrame>> m_activeFrames;
		std::shared_ptr<const glim::EstimationFrame> m_latestFrame;
		int m_nMapPoints = 400000;
		int m_nLiveFrames = 100;
		uint64_t m_mapIntervalNs = 200 * kNsPerMs;
		uint64_t m_mapUpdatedNs = 0;
		size_t m_mapPoints = 0;
		size_t m_processedFrames = 0;
		size_t m_imuSamples = 0;
		uint64_t m_maxIMUGapNs = 0;
		double m_frameIntervalMs = 0.0;
		double m_processingMs = 0.0;
		// Cumulative work time, including polls that do not produce a pose.
		std::array<uint64_t, 6> m_stageTimeNs{};
		size_t m_updates = 0;
		size_t m_inputPoints = 0;
		size_t m_registrationPoints = 0;
		double m_submapStamp = -1.0;
	};
}
#endif
