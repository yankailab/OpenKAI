// w_GLIM.cpp
// Created on: Nov 12, 2024
// Author: yankai

#include "w_GLIM.h"
#include "../Instance/JsonOrder.h"
#include "../Universe/Geometry/PointCloud/w_PCLFile.h"

#include <filesystem>
#include <glim/util/config.hpp>
#include <glim/preprocess/cloud_preprocessor.hpp>
#include <glim/odometry/odometry_estimation_base.hpp>
#include <glim/odometry/odometry_estimation_cpu.hpp>
#include <glim/odometry/odometry_estimation_ct.hpp>
#include <glim/mapping/sub_mapping_base.hpp>
#include <glim/mapping/sub_mapping.hpp>
#include <glim/mapping/global_mapping_base.hpp>
#include <glim/mapping/global_mapping.hpp>

namespace kai
{
	namespace
	{
		// GLIM's configuration is process-wide. Never replace it beneath a session.
		std::mutex configMutex;
		string configuredPath;

		// Native SubMapping delays one input for IMU interpolation, including when
		// IMU is disabled. Its end-of-sequence API does not drain that lookahead.
		class IMUFreeSubMapping : public glim::SubMapping
		{
		public:
			explicit IMUFreeSubMapping(const glim::SubMappingParams &params)
			    : glim::SubMapping(params)
			{
			}

			void insert_frame(const glim::EstimationFrame::ConstPtr &frame) override
			{
				glim::SubMapping::insert_frame(frame);
				m_lastFrame = frame;
			}

			vector<glim::SubMap::Ptr> submit_end_of_sequence() override
			{
				// A repeated final frame supplies lookahead only. The real final
				// frame is processed once; the sentinel dies with this mapper.
				auto last = std::move(m_lastFrame);
				if (last)
				{
					glim::SubMapping::insert_frame(last);
				}
				auto submaps = glim::SubMapping::get_submaps();
				const auto tail = glim::SubMapping::submit_end_of_sequence();
				submaps.insert(submaps.end(), tail.begin(), tail.end());
				return submaps;
			}

		private:
			glim::EstimationFrame::ConstPtr m_lastFrame;
		};

		void checkParameterRange(const json &value, const string &name, double low, double high,
		                         bool integer = false)
		{
			if (!value.is_number() || (integer && !value.is_number_integer()) ||
			    !std::isfinite(value.get<double>()) || value.get<double>() < low ||
			    value.get<double>() > high)
			{
				throw std::invalid_argument(name + " must be " +
				                            (integer ? "an integer" : "a number") + " between " +
				                            std::to_string(low) + " and " + std::to_string(high));
			}
		}

		template <size_t capacity>
		void recordStage(std::array<uint64_t, capacity> &stageTimeNs, uint64_t &checkpoint,
		                 size_t stage)
		{
			const uint64_t now = getTns();
			stageTimeNs[stage] += now - checkpoint;
			checkpoint = now;
		}

		glim::Config config(const string &configPath, const json &root, const string &name)
		{
			return glim::Config(
			    (std::filesystem::path(configPath) / root.value(name, name + ".json")).string());
		}

		glim::Config readConfig(const string &name)
		{
			const string path = glim::GlobalConfig::get_config_path(name);
			if (!std::filesystem::is_regular_file(path))
			{
				throw std::runtime_error("Missing GLIM config: " + path);
			}
			return glim::Config(path);
		}
	}

	static void append(const gtsam_points::PointCloud::ConstPtr &cloud, const Isometry3d &pose,
		const Vector3f &color, size_t stride, size_t &offset, vector<GEOMETRY_POINT> &points,
		uint64_t tStamp)
	{
		if (!cloud || !cloud->points)
		{
			return;
		}
		// Cache the column-major affine coefficients once per cloud. Expanding
		// this small kernel avoids an Eigen expression/evaluator per map point
		// in Debug builds, while keeping the original double-precision transform.
		const double *m = pose.data();
		for (size_t i = (stride - offset % stride) % stride; i < cloud->size(); i += stride)
		{
			const double *p = cloud->points[i].data();
			const float x = m[0] * p[0] + m[4] * p[1] + m[8] * p[2] + m[12] * p[3];
			const float y = m[1] * p[0] + m[5] * p[1] + m[9] * p[2] + m[13] * p[3];
			const float z = m[2] * p[0] + m[6] * p[1] + m[10] * p[2] + m[14] * p[3];
			if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z))
			{
				continue;
			}
			const Vector3f point(x, y, z);
			points.push_back({point, color, tStamp});
		}
		offset += cloud->size();
	}

	static const char *trackingState(const string &error, const std::atomic_bool &tracking,
		float quality, const std::shared_ptr<const glim::EstimationFrame> &latest)
	{
		if (!error.empty())
		{
			return "error";
		}
		if (!tracking)
		{
			return "stopped";
		}
		if (quality > 0)
		{
			return "tracking";
		}
		return latest ? "waiting" : "initializing";
	}

	w_GLIM::w_GLIM() = default;

	w_GLIM::~w_GLIM()
	{
		// Join the OpenKAI worker before destroying GLIM or base-class state.
		if (m_pT)
		{
			m_pT->join();
		}
		stopTracking();
	}

	bool w_GLIM::loadConfig(void)
	{
		IF_F(!w_SLAMBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "configPath", m_configPath);
		jKv(config, "bMapping", m_bMapping);
		jKv(config, "nMinPoints", m_nMinPoints);
		jKv(config, "nMapPoints", m_nMapPoints);
		jKv(config, "nLiveFrames", m_nLiveFrames);
		jKv(config, "tMapUpdateNs", m_mapIntervalNs);
		jKv(config, "bPublishLiveMap", m_bPublishLiveMap);
		jKv(config, "exportPath", m_exportPath);
		IF_Le_F(m_configPath.empty(), "GLIM configPath is required");
		IF_Le_F(m_nMinPoints < 10, "GLIM nMinPoints must be at least 10");
		IF_Le_F(m_nMapPoints < 1 || m_nLiveFrames < 1, "GLIM map limits must be positive");
		try
		{
			m_parameters = parameterDefaults();
			applyParameters(validatedParameters(config.value("parameters", json::object())));
		}
		catch (const std::exception &cause)
		{
			LOG_E(cause.what());
			return false;
		}
		m_session = getTns();
		return true;
	}

	bool w_GLIM::link(InstanceMgr *pM)
	{
		IF_F(!w_SLAMBase::link(pM));
		const json &config = *m_pJ;
		string name;
		jKv(config, "d_PCLFrameOut", name);
		m_pGlobalMapout = name.empty() ? nullptr
		                               : dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(
		                                   pM->findDataObject(name)));
		IF_Le_F(!name.empty() && !m_pGlobalMapout, "Cannot find d_PCLFrameOut: " + name);
		IF_Le_F(m_pGlobalMapout && m_pGlobalMapout == m_pPCLin,
		        "GLIM input and output must be different d_PCLFrame streams");
		name.clear();
		jKv(config, "d_PCLMapOut", name);
		m_pSubmapStreamout =
		    dynamic_cast<d_PCLMap *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!name.empty() && !m_pSubmapStreamout, "Cannot find d_PCLMapOut: " + name);
		return true;
	}

	void w_GLIM::jsonCmd(const json &request, void *pJSONBase)
	{
		auto *transport = static_cast<w_JSONBase *>(pJSONBase);
		if (!transport || !request.is_object() || !request.contains("cmd") ||
		    !request["cmd"].is_string())
		{
			return;
		}
		const string cmd = request["cmd"].get<string>();
		json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", true}};
		if (request.contains("requestId"))
		{
			reply["requestId"] = request["requestId"];
		}
		try
		{
			if (cmd == "start")
			{
				reply["bSuccess"] = startTracking();
			}
			else if (cmd == "stop")
			{
				stopTracking();
			}
			else if (cmd == "reset")
			{
				reset();
			}
			else if (cmd == "setConfig")
			{
				auto lock = lockSLAM();
				if (m_bTracking)
				{
					throw std::runtime_error("Stop SLAM before changing parameters");
				}
				applyParameters(validatedParameters(request.at("config")));
			}
			else if (cmd == "saveConfig")
			{
				reply["bSuccess"] = saveConfig(true);
				if (!reply["bSuccess"].get<bool>())
				{
					reply["error"] = "Could not save the launch configuration";
				}
			}
			else if (cmd == "savePointCloud")
			{
				string path = request.value("path", string());
				if (path.empty())
				{
					std::filesystem::create_directories(m_exportPath);
					path = (std::filesystem::path(m_exportPath) /
					        ("map-" + std::to_string(getTns()) + ".ply"))
					           .string();
				}
				size_t points = 0;
				string error;
				reply["bSuccess"] = savePointCloud(path, points, error);
				reply["path"] = std::filesystem::absolute(path).string();
				reply["points"] = points;
				if (!error.empty())
				{
					reply["error"] = error;
				}
			}
			else if (cmd == "getConfig")
			{
			}
			else if (cmd != "getStatus")
			{
				reply["bSuccess"] = false;
				reply["error"] = "Unknown GLIM command: " + cmd;
			}
			if (cmd == "getConfig" || cmd == "setConfig" || cmd == "saveConfig")
			{
				auto lock = lockSLAM();
				reply["config"] = m_parameters;
				reply["configFile"] = m_pJcfg->getFileName();
			}
			reply["status"] = status();
			// A previous session failure belongs to status, not to a successful
			// getConfig/saveConfig request used to diagnose and fix that failure.
			if (cmd == "start" && !reply["status"]["error"].get<string>().empty())
			{
				reply["bSuccess"] = false;
				reply["error"] = reply["status"]["error"];
			}
		}
		catch (const std::exception &cause)
		{
			reply["bSuccess"] = false;
			reply["error"] = cause.what();
		}
		const JsonOrder order(reply, JsonOrder::Reply::Status);
		transport->sendJson(reply);
	}

	json w_GLIM::status(void)
	{
		auto lock = lockSLAM();
		const float quality = confidence();
		const Isometry3d pose =
		    mapCorrection() * (m_pTf ? m_pTf->getPoseCombined() : Isometry3d::Identity());
		const Quaterniond orientation(pose.linear());
		const auto &r = pose.linear();
		const Vector3d angles(std::atan2(r(2, 1), r(2, 2)),
		    std::atan2(-r(2, 0), std::hypot(r(2, 1), r(2, 2))), std::atan2(r(1, 0), r(0, 0)));
		return {
		    {"state", trackingState(m_slamError, m_bTracking, quality, m_latestFrame)},
		    {"tracking", m_bTracking.load()},
		    {"poseValid", static_cast<bool>(m_latestFrame)},
		    {"poseFresh", quality > 0},
		    {"confidence", quality},
		    {"error", m_slamError},
		    {"mapping", m_bMapping},
		    {"position", {pose.translation().x(), pose.translation().y(), pose.translation().z()}},
		    {"orientation", {orientation.x(), orientation.y(), orientation.z(), orientation.w()}},
		    {"angles", {angles.x() * 180 / M_PI, angles.y() * 180 / M_PI, angles.z() * 180 / M_PI}},
		    {"poseTimestampNs", std::to_string(m_latestFrame ? sec2nsec(m_latestFrame->stamp) : 0)},
		    {"inputTimestampNs", std::to_string(m_tStampLastFrame)},
		    {"frames", m_processedFrames},
		    {"imuSamples", m_imuSamples},
		    {"maxIMUGapNs", m_maxIMUGapNs},
		    {"frameIntervalMs", m_frameIntervalMs},
		    {"processingMs", m_processingMs},
		    {"updates", m_updates},
		    {"inputPoints", m_inputPoints},
		    {"registrationPoints", m_registrationPoints},
		    {"workMs",
		     {{"imu", m_stageTimeNs[0] / static_cast<double>(kNsPerMs)},
		      {"input", m_stageTimeNs[1] / static_cast<double>(kNsPerMs)},
		      {"preprocess", m_stageTimeNs[2] / static_cast<double>(kNsPerMs)},
		      {"odometry", m_stageTimeNs[3] / static_cast<double>(kNsPerMs)},
		      {"mapping", m_stageTimeNs[4] / static_cast<double>(kNsPerMs)},
		      {"publishMap", m_stageTimeNs[5] / static_cast<double>(kNsPerMs)}}},
		    {"session", std::to_string(m_session)},
		    {"submapTimestampNs", std::to_string(m_tSubmapUpdated)},
		    {"canSavePointCloud", !m_submaps.empty() || !m_liveFrames.empty()},
		    {"mapPoints", m_bPublishLiveMap ? m_mapPoints : m_submapPoints},
		    {"submaps", m_submaps.size()},
		    {"liveFrames", m_liveFrames.size()},
		    {"mapTimestampNs", std::to_string(m_mapUpdatedNs)},
		    {"mapOutput", m_pGlobalMapout ? m_pGlobalMapout->getName() : ""},
		    {"frame", "map"}};
	}

	bool w_GLIM::saveConfig(bool bExport)
	{
		auto lock = lockSLAM();
		if (m_bTracking)
		{
			LOG_E("Stop SLAM before saving parameters");
			return false;
		}

		IF_F(!w_SLAMBase::saveConfig(false));

		json &config = *m_pJ;
		config["configPath"] = m_configPath;
		config["bMapping"] = m_bMapping;
		config["nMinPoints"] = m_nMinPoints;
		config["nMapPoints"] = m_nMapPoints;
		config["nLiveFrames"] = m_nLiveFrames;
		config["tMapUpdateNs"] = m_mapIntervalNs;
		config["bPublishLiveMap"] = m_bPublishLiveMap;
		config["exportPath"] = m_exportPath;

		json &parameters = config["parameters"];
		if (!parameters.is_object())
		{
			parameters = json::object();
		}
		parameters.update(m_parameters, true);
		parameters["bMapping"] = m_bMapping;
		parameters["nMinPoints"] = m_nMinPoints;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_GLIM::savePointCloud(const string &path, size_t &count, string &error)
	{
		count = 0;
		if (std::filesystem::path(path).extension() != ".ply")
		{
			error = "Point-cloud filename must end in .ply";
			return false;
		}
		vector<GEOMETRY_POINT> points;
		{
			auto lock = lockSLAM();
			// Copy all completed submaps and the retained unfinished preview.
			// File IO happens after releasing the estimator's lock.
			collectMapPoints(points, 0, true, getTns());
		}
		if (points.empty())
		{
			error = "No map points are available to save";
			return false;
		}
		IF_F(!w_PCLFile::savePLY(path, points, &error));
		count = points.size();
		return true;
	}

	bool w_GLIM::saveMap(const string &path)
	{
		auto lock = lockSLAM();
		IF_Le_F(m_bTracking || !m_globalMapping || path.empty(),
		        "Stop a GLIM mapping session before saveMap");
		try
		{
			std::filesystem::create_directories(path);
			m_globalMapping->save(path);
			return true;
		}
		catch (const std::exception &cause)
		{
			LOG_E(string("Cannot save GLIM map: ") + cause.what());
			return false;
		}
	}

	bool w_GLIM::startSLAM(void)
	{
		resetSLAM();
		std::lock_guard<std::mutex> lock(configMutex);
		const string path = std::filesystem::canonical(m_configPath).string();
		IF_Le_F(!std::filesystem::is_regular_file(path + "/config.json"),
		        "Missing GLIM config.json: " + path);
		IF_Le_F(!configuredPath.empty() && configuredPath != path,
		        "All GLIM modules must use the same configPath in one process");
		if (configuredPath.empty())
		{
			glim::GlobalConfig::instance(path, true);
			configuredPath = path;
		}

		readConfig("config_sensors");
		readConfig("config_preprocess");
		const auto odomConfig = readConfig("config_odometry");
		const auto odomLibrary = odomConfig.param<string>("odometry_estimation", "so_name", "");
		IF_Le_F(odomLibrary.empty(), "Missing GLIM odometry so_name");
		if (odomLibrary == "libodometry_estimation_ct.so")
		{
			glim::OdometryEstimationCTParams parameters;
			const auto &odometry = m_parameters["odometry"];
			parameters.ivox_resolution = odometry["voxelResolution"].get<double>();
			parameters.lm_max_iterations = odometry["iterations"].get<int>();
			parameters.num_threads = odometry["threads"].get<int>();
			m_odometry = std::make_shared<glim::OdometryEstimationCT>(parameters);
		}
		else if (odomLibrary == "libodometry_estimation_cpu.so")
		{
			glim::OdometryEstimationCPUParams parameters;
			const auto &odometry = m_parameters["odometry"];
			parameters.ivox_resolution = parameters.vgicp_resolution =
			    odometry["voxelResolution"].get<double>();
			parameters.max_iterations = odometry["iterations"].get<int>();
			parameters.num_threads = odometry["threads"].get<int>();
			m_odometry = std::make_shared<glim::OdometryEstimationCPU>(parameters);
		}
		else
		{
			m_odometry = glim::OdometryEstimationBase::load_module(odomLibrary);
		}
		IF_Le_F(!m_odometry, "Cannot load GLIM odometry: " + odomLibrary);
		m_bRequiresIMU = m_odometry->requires_imu();
		IF_Le_F(m_bRequiresIMU && !m_pIMUin, "Selected GLIM odometry requires d_IMUStreamIn");

		glim::CloudPreprocessorParams params;
		const auto &pre = m_parameters["preprocess"];
		params.distance_near_thresh = pre["distanceNear"].get<double>();
		params.distance_far_thresh = pre["distanceFar"].get<double>();
		params.downsample_resolution = pre["voxelResolution"].get<double>();
		params.downsample_target = pre["targetPoints"].get<int>();
		params.k_correspondences = pre["kNeighbors"].get<int>();
		params.num_threads = pre["threads"].get<int>();
		// CloudPreprocessorParams reads the sensor's shutter model. Depth-camera
		// profiles use one exposure; scanning LiDAR profiles preserve point times.
		m_bGlobalShutter = params.global_shutter;
		m_nMinPoints = std::max(m_nMinPoints, params.k_correspondences + 1);
		m_distanceNear = params.distance_near_thresh;
		m_distanceFar = params.distance_far_thresh;
		m_preprocessor = std::make_unique<glim::CloudPreprocessor>(params);

		if (m_bMapping)
		{
			const auto subConfig = readConfig("config_sub_mapping");
			const auto globalConfig = readConfig("config_global_mapping");
			IF_Le_F(!m_pIMUin && (subConfig.param<bool>("sub_mapping", "enable_imu", true) ||
			                      globalConfig.param<bool>("global_mapping", "enable_imu", true)),
			        "GLIM mapping with enable_imu requires d_IMUStreamIn");
			const auto subLibrary = subConfig.param<string>("sub_mapping", "so_name", "");
			const auto globalLibrary = globalConfig.param<string>("global_mapping", "so_name", "");
			IF_Le_F(subLibrary.empty() || globalLibrary.empty(), "Missing GLIM mapping so_name");
			if (m_parameters.contains("submap"))
			{
				glim::SubMappingParams parameters;
				const auto &submap = m_parameters["submap"];
				parameters.max_num_keyframes = submap["keyframes"].get<int>();
				parameters.keyframe_update_strategy = submap["keyframeStrategy"].get<string>();
				parameters.keyframe_update_interval_trans =
				    submap["keyframeTranslation"].get<double>();
				parameters.keyframe_update_interval_rot = submap["keyframeRotation"].get<double>();
				parameters.max_keyframe_overlap = submap["maxOverlap"].get<double>();
				parameters.submap_downsample_resolution = submap["voxelResolution"].get<double>();
				if (parameters.enable_imu)
				{
					m_subMapping = std::make_shared<glim::SubMapping>(parameters);
				}
				else
				{
					m_subMapping = std::make_shared<IMUFreeSubMapping>(parameters);
				}
			}
			else
			{
				m_subMapping = glim::SubMappingBase::load_module(subLibrary);
			}
			if (m_parameters.contains("global"))
			{
				glim::GlobalMappingParams parameters;
				const auto &global = m_parameters["global"];
				parameters.submap_voxel_resolution = global["voxelResolution"].get<double>();
				parameters.submap_voxel_resolution_max =
				    globalConfig.has_param("global_mapping", "submap_voxel_resolution_max")
				        ?
				    std::max(parameters.submap_voxel_resolution,
					         parameters.submap_voxel_resolution_max)
				        : parameters.submap_voxel_resolution;
				parameters.max_implicit_loop_distance = global["loopDistance"].get<double>();
				parameters.min_implicit_loop_overlap = global["loopOverlap"].get<double>();
				m_globalMapping = std::make_shared<glim::GlobalMapping>(parameters);
			}
			else
			{
				m_globalMapping = glim::GlobalMappingBase::load_module(globalLibrary);
			}
			IF_Le_F(!m_subMapping || !m_globalMapping, "Cannot load GLIM mapping modules");
		}
		return true;
	}

	void w_GLIM::stopSLAM(void)
	{
		if (m_odometry)
		{
			insertMappingFrames(m_odometry->get_remaining_frames());
		}
		// CT inherits an empty get_remaining_frames(). Its final window still
		// belongs in the map, even for scans shorter than the smoother lag.
		// Frames returned above were erased, so this also avoids duplicate input.
		vector<glim::EstimationFrame::ConstPtr> remaining;
		remaining.reserve(m_activeFrames.size());
		for (const auto &entry : m_activeFrames)
		{
			remaining.push_back(entry.second);
		}
		insertMappingFrames(remaining);
		collectSubmaps();
		if (m_subMapping && m_globalMapping)
		{
			for (const auto &submap : m_subMapping->submit_end_of_sequence())
			{
				insertSubmap(submap);
			}
			m_globalMapping->optimize();
			refreshSubmapPoses();
		}
		publishMap(true);
		m_pendingFrame.reset();
		m_pendingFrameEndNs = 0;
		m_odometry.reset();
		m_subMapping.reset();
		m_preprocessor.reset();
	}

	void w_GLIM::resetSLAM(void)
	{
		if (m_pGlobalMapout)
		{
			m_pGlobalMapout->set({});
		}
		m_submaps.clear();
		m_liveFrames.clear();
		m_activeFrames.clear();
		m_latestFrame.reset();
		m_submapPoints = 0;
		++m_session;
		m_tSubmapUpdated = getTns();
		m_mapDirty = false;
		if (m_pSubmapStreamout)
		{
			m_pSubmapStreamout->set({}, m_session, m_tSubmapUpdated);
		}
		m_mapUpdatedNs = m_mapPoints = m_processedFrames = 0;
		m_imuSamples = m_maxIMUGapNs = 0;
		m_frameIntervalMs = m_processingMs = 0.0;
		m_stageTimeNs.fill(0);
		m_updates = m_inputPoints = m_registrationPoints = 0;
		m_submapStamp = -1.0;
		if (m_pTf)
		{
			m_pTf->setTranslation(Vector3d::Zero());
			m_pTf->setRotation(Quaterniond::Identity(), true);
		}
		m_pendingFrame.reset();
		m_pendingFrameEndNs = 0;
		m_odometry.reset();
		m_subMapping.reset();
		m_globalMapping.reset();
		m_preprocessor.reset();
	}

	void w_GLIM::updateSLAM(void)
	{
		const uint64_t started = getTns();
		uint64_t checkpoint = started;
		++m_updates;
		Vector3d acc;
		Vector3d gyro;
		uint64_t stamp = 0;
		uint64_t previousIMU = m_tStampLastIMU;
		while (readIMU(acc, gyro, stamp))
		{
			if (previousIMU)
			{
				m_maxIMUGapNs = std::max(m_maxIMUGapNs, stamp - previousIMU);
			}
			previousIMU = stamp;
			++m_imuSamples;
			const double seconds = nsec2sec<double>(stamp);
			m_odometry->insert_imu(seconds, acc, gyro);
			if (m_subMapping)
			{
				m_subMapping->insert_imu(seconds, acc, gyro);
			}
			if (m_globalMapping)
			{
				m_globalMapping->insert_imu(seconds, acc, gyro);
			}
		}
		recordStage(m_stageTimeNs, checkpoint, 0);

		const uint64_t previousFrame = m_tStampLastFrame;
		if (readPointCloud(m_vInputPoints, stamp))
		{
			if (previousFrame)
			{
				m_frameIntervalMs = (stamp - previousFrame) / static_cast<double>(kNsPerMs);
			}
			auto raw = std::make_shared<glim::RawPoints>();
			raw->stamp = nsec2sec<double>(stamp);
			raw->points.reserve(m_vInputPoints.size());
			raw->times.reserve(m_vInputPoints.size());
			uint64_t scanEnd = stamp;
			for (const auto &point : m_vInputPoints)
			{
				const float *pPoint = point.m_vP.data();
				if (!m_bGlobalShutter && point.m_tStamp < stamp)
				{
					throw std::runtime_error(
					    "LiDAR point timestamp precedes frame start; check capture timestamps");
				}
				raw->points.emplace_back(pPoint[0], pPoint[1], pPoint[2], 1.0);
				// Subtract nanoseconds before conversion to retain precision even
				// when a synchronized sensor uses an absolute epoch timestamp.
				raw->times.push_back(
				    m_bGlobalShutter ? 0.0 : nsec2sec<double>(point.m_tStamp - stamp));
				if (!m_bGlobalShutter)
				{
					scanEnd = std::max(scanEnd, point.m_tStamp);
				}
			}
			m_pendingFrame = raw;
			m_pendingFrameEndNs = scanEnd;
		}
		recordStage(m_stageTimeNs, checkpoint, 1);

		IF_(!m_pendingFrame);
		// Deskewing needs IMU coverage through the final point of a scan.
		// Keep at most the newest frame when the estimator falls behind.
		IF_(m_bRequiresIMU && m_tStampLastIMU <= m_pendingFrameEndNs);
		auto raw = std::move(m_pendingFrame);
		m_inputPoints = raw->size();
		if (raw->size() < m_nMinPoints)
		{
			setConfidence(0.0f);
			return;
		}
		auto frame = m_preprocessor->preprocess(raw);
		recordStage(m_stageTimeNs, checkpoint, 2);
		m_registrationPoints = frame ? frame->size() : 0;
		if (!frame || frame->size() < m_nMinPoints)
		{
			setConfidence(0.0f);
			return;
		}
		frame->raw_points = raw;
		vector<glim::EstimationFrame::ConstPtr> marginalized;
		auto result = m_odometry->insert_frame(frame, marginalized);
		recordStage(m_stageTimeNs, checkpoint, 3);
		++m_processedFrames;
		if (result)
		{
			if (!m_bRequiresIMU)
			{
				m_activeFrames[result->id] = result;
			}
			// GLIM has no scalar tracking-quality score: report fresh pose availability.
			if (publishPose(result->T_world_lidar, 100.0f))
			{
				m_latestFrame = result->clone_wo_points();
				// Retain a bounded preview for on-demand PLY export, even when no
				// legacy global-map output is connected. It is never streamed.
				if (result->frame)
				{
					// Retain processed points only, not full-resolution raw clouds,
					// voxel maps or backend-specific state for every preview frame.
					auto preview = result->clone_wo_points();
					preview->frame = result->frame;
					m_liveFrames.push_back({preview, result});
				}
				while (m_liveFrames.size() > static_cast<size_t>(m_nLiveFrames))
				{
					m_liveFrames.pop_front();
				}
			}
		}
		else
		{
			setConfidence(0.0f);
		}
		insertMappingFrames(marginalized);
		collectSubmaps();
		recordStage(m_stageTimeNs, checkpoint, 4);
		publishMap();
		recordStage(m_stageTimeNs, checkpoint, 5);
		m_processingMs = (getTns() - started) / static_cast<double>(kNsPerMs);
	}

	bool w_GLIM::validInputPoint(const GEOMETRY_POINT &point) const
	{
		if (!w_SLAMBase::validInputPoint(point))
		{
			return false;
		}
		const Vector3d position = point.m_vP.cast<double>();
		const double distanceSquared = position.squaredNorm();
		return distanceSquared > m_distanceNear * m_distanceNear &&
		       distanceSquared < m_distanceFar * m_distanceFar;
	}

	void w_GLIM::insertMappingFrames(const vector<glim::EstimationFrame::ConstPtr> &frames)
	{
		for (const auto &frame : frames)
		{
			IF_CONT(!frame);
			m_activeFrames.erase(frame->id);
			// Replace preview poses with the smoother's final marginalized poses.
			for (auto &live : m_liveFrames)
			{
				if (live.m_preview->id == frame->id)
				{
					auto refined = frame->clone_wo_points();
					refined->frame = frame->frame ? frame->frame : live.m_preview->frame;
					live.m_preview = refined;
					live.m_source.reset();
					break;
				}
			}
			if (m_subMapping)
			{
				m_subMapping->insert_frame(frame);
			}
		}
	}

	void w_GLIM::collectSubmaps(void)
	{
		IF_(!m_subMapping || !m_globalMapping);
		for (const auto &submap : m_subMapping->get_submaps())
		{
			insertSubmap(submap);
		}
	}

	void w_GLIM::insertSubmap(const std::shared_ptr<glim::SubMap> &submap)
	{
		IF_(!submap);
		m_globalMapping->insert_submap(submap);
		// The synchronous mapping backend updates these shared submap poses on
		// this same worker, under m_mtxSLAM. No process-global callbacks needed.
		m_submaps.push_back(submap);
		refreshSubmapPoses();
		if (!submap->odom_frames.empty())
		{
			m_submapStamp = std::max(m_submapStamp, submap->odom_frames.back()->stamp);
		}
		while (!m_liveFrames.empty() && m_liveFrames.front().m_preview->stamp <= m_submapStamp)
		{
			m_liveFrames.pop_front();
		}
	}

	void w_GLIM::publishMap(bool force)
	{
		IF_(!m_pGlobalMapout);
		IF_(!force && !m_bPublishLiveMap && !m_mapDirty);
		const uint64_t now = getTns();
		IF_(!force && m_mapUpdatedNs && now - m_mapUpdatedNs < m_mapIntervalNs);
		vector<GEOMETRY_POINT> points;
		collectMapPoints(points, static_cast<size_t>(m_nMapPoints), m_bPublishLiveMap, now);
		m_mapPoints = points.size();
		m_pGlobalMapout->set(points, now);
		m_mapUpdatedNs = now;
		m_mapDirty = false;
	}

	Isometry3d w_GLIM::mapCorrection() const
	{
		if (m_submaps.empty() || m_submaps.back()->odom_frames.empty())
		{
			return Isometry3d::Identity();
		}
		const auto &submap = m_submaps.back();
		return submap->T_world_origin * submap->origin_odom_frame()->T_world_sensor().inverse();
	}

	json w_GLIM::parameterDefaults() const
	{
		std::ifstream input(std::filesystem::path(m_configPath) / "config.json");
		if (!input)
		{
			throw std::runtime_error("Cannot read GLIM config.json: " + m_configPath);
		}
		const auto root = json::parse(input, nullptr, true, true).at("global");
		const auto preprocess = config(m_configPath, root, "config_preprocess");
		json result = {
		    {"bMapping", m_bMapping}, {"nMinPoints", m_nMinPoints},
		    {"preprocess", {
		      {"distanceNear", preprocess.param<double>("preprocess", "distance_near_thresh", 1.0)},
		      {"distanceFar", preprocess.param<double>("preprocess", "distance_far_thresh", 100.0)},
		      {"voxelResolution",
		       preprocess.param<double>("preprocess", "downsample_resolution", .15)},
		      {"targetPoints", preprocess.param<int>("preprocess", "random_downsample_target", 0)},
		      {"kNeighbors", preprocess.param<int>("preprocess", "k_correspondences", 8)},
		      {"threads", preprocess.param<int>("preprocess", "num_threads", 2)}}}};
		const auto odometry = config(m_configPath, root, "config_odometry");
		const auto odometryLibrary = odometry.param<string>("odometry_estimation", "so_name", "");
		if (odometryLibrary == "libodometry_estimation_ct.so")
		{
			result["odometry"] = {
			    {"voxelResolution",
			     odometry.param<double>("odometry_estimation", "ivox_resolution", 1.0)},
			    {"iterations", odometry.param<int>("odometry_estimation", "lm_max_iterations", 10)},
			    {"threads", odometry.param<int>("odometry_estimation", "num_threads", 2)}};
		}
		else if (odometryLibrary == "libodometry_estimation_cpu.so")
		{
			result["odometry"] = {
			    {"voxelResolution",
			     odometry.param<double>(
			         "odometry_estimation",
			         odometry.param<string>("odometry_estimation",
			                                "registration_type",
			                                "VGICP") == "GICP"
		                 ? "ivox_resolution"
		                 : "vgicp_resolution",
			         .5)},
			    {"iterations", odometry.param<int>("odometry_estimation", "max_iterations", 5)},
			    {"threads", odometry.param<int>("odometry_estimation", "num_threads", 2)}};
		}
		const auto submapConfig = config(m_configPath, root, "config_sub_mapping");
		if (submapConfig.param<string>("sub_mapping", "so_name", "") == "libsub_mapping.so")
		{
			result["submap"] = {
			    {"keyframes", submapConfig.param<int>("sub_mapping", "max_num_keyframes", 15)},
			    {"keyframeStrategy",
			     submapConfig.param<string>("sub_mapping", "keyframe_update_strategy", "OVERLAP")},
			    {"keyframeTranslation",
			     submapConfig.param<double>("sub_mapping", "keyframe_update_interval_trans", 1.0)},
			    {"keyframeRotation",
			     submapConfig.param<double>("sub_mapping", "keyframe_update_interval_rot", 3.15)},
			    {"maxOverlap",
			     submapConfig.param<double>("sub_mapping", "max_keyframe_overlap", .8)},
			    {"voxelResolution",
			     submapConfig.param<double>("sub_mapping", "submap_downsample_resolution", .25)}};
		}
		const auto globalConfig = config(m_configPath, root, "config_global_mapping");
		if (globalConfig.param<string>("global_mapping", "so_name", "") == "libglobal_mapping.so")
		{
			result["global"] = {
			    {"voxelResolution",
			     globalConfig.param<double>("global_mapping", "submap_voxel_resolution", 1.0)},
			    {"loopDistance",
			     globalConfig.param<double>("global_mapping", "max_implicit_loop_distance", 100.0)},
			    {"loopOverlap",
			     globalConfig.param<double>("global_mapping", "min_implicit_loop_overlap", .1)}};
		}
		return result;
	}

	json w_GLIM::validatedParameters(const json &values) const
	{
		if (!values.is_object())
		{
			throw std::invalid_argument("config must be an object");
		}
		json result = m_parameters;
		for (const auto &field : values.items())
		{
			if (!result.contains(field.key()))
			{
				throw std::invalid_argument("Unknown GLIM parameter: " + field.key());
			}
			if (!result[field.key()].is_object())
			{
				result[field.key()] = field.value();
			}
			else
			{
				if (!field.value().is_object())
				{
					throw std::invalid_argument(field.key() + " must be an object");
				}
				for (const auto &item : field.value().items())
				{
					if (!result[field.key()].contains(item.key()))
					{
						throw std::invalid_argument(
						    "Unknown GLIM parameter: " + field.key() + "." + item.key());
					}
					result[field.key()][item.key()] = item.value();
				}
			}
		}
		if (!result["bMapping"].is_boolean())
		{
			throw std::invalid_argument("bMapping must be a boolean");
		}
		checkParameterRange(result["nMinPoints"], "nMinPoints", 10, 1000000, true);
		const auto &preprocess = result["preprocess"];
		checkParameterRange(preprocess["distanceNear"], "preprocess.distanceNear", 0, 100000);
		checkParameterRange(preprocess["distanceFar"], "preprocess.distanceFar", .001, 100000);
		if (preprocess["distanceFar"].get<double>() <= preprocess["distanceNear"].get<double>())
		{
			throw std::invalid_argument("distanceFar must exceed distanceNear");
		}
		checkParameterRange(preprocess["voxelResolution"], "preprocess.voxelResolution", .001,
		                    1000);
		checkParameterRange(preprocess["targetPoints"], "preprocess.targetPoints", 0, 1000000,
		                    true);
		checkParameterRange(preprocess["kNeighbors"], "preprocess.kNeighbors", 3, 1000, true);
		checkParameterRange(preprocess["threads"], "preprocess.threads", 1, 128, true);
		if (result["nMinPoints"].get<int>() <= preprocess["kNeighbors"].get<int>())
		{
			throw std::invalid_argument("nMinPoints must exceed kNeighbors");
		}
		if (preprocess["targetPoints"].get<int>() &&
		    preprocess["targetPoints"].get<int>() < result["nMinPoints"].get<int>())
		{
			throw std::invalid_argument(
			    "targetPoints must be zero (automatic) or at least nMinPoints");
		}
		if (result.contains("odometry"))
		{
			const auto &odometry = result["odometry"];
			checkParameterRange(odometry["voxelResolution"], "odometry.voxelResolution", .001,
			                    1000);
			checkParameterRange(odometry["iterations"], "odometry.iterations", 1, 1000, true);
			checkParameterRange(odometry["threads"], "odometry.threads", 1, 128, true);
		}
		if (result.contains("submap"))
		{
			const auto &submap = result["submap"];
			checkParameterRange(submap["keyframes"], "submap.keyframes", 2, 1000, true);
			if (submap["keyframeStrategy"] != "OVERLAP" &&
			    submap["keyframeStrategy"] != "DISPLACEMENT")
			{
				throw std::invalid_argument("keyframeStrategy must be OVERLAP or DISPLACEMENT");
			}
			checkParameterRange(submap["keyframeTranslation"], "submap.keyframeTranslation", 0,
			                    10000);
			checkParameterRange(submap["keyframeRotation"], "submap.keyframeRotation", 0, 2 * M_PI);
			checkParameterRange(submap["maxOverlap"], "submap.maxOverlap", 0, 1);
			checkParameterRange(submap["voxelResolution"], "submap.voxelResolution", .001, 1000);
		}
		if (result.contains("global"))
		{
			const auto &global = result["global"];
			checkParameterRange(global["voxelResolution"], "global.voxelResolution", .001, 1000);
			checkParameterRange(global["loopDistance"], "global.loopDistance", 0, 100000);
			checkParameterRange(global["loopOverlap"], "global.loopOverlap", 0, 1);
		}
		return result;
	}

	void w_GLIM::applyParameters(const json &values)
	{
		m_parameters = values;
		m_bMapping = values["bMapping"].get<bool>();
		m_nMinPoints = values["nMinPoints"].get<int>();
	}

	void w_GLIM::refreshSubmapPoses()
	{
		m_mapDirty = true;
		m_tSubmapUpdated = getTns();
		m_submapPoints = 0;
		vector<d_PCLMap::Submap> submaps;
		if (m_pSubmapStreamout)
		{
			submaps.reserve(m_submaps.size());
		}
		for (size_t submapIdx = 0; submapIdx < m_submaps.size(); ++submapIdx)
		{
			const auto &source = m_submaps[submapIdx];
			if (!m_pSubmapStreamout)
			{
				if (source->frame)
				{
					m_submapPoints += source->frame->size();
				}
				continue;
			}
			d_PCLMap::Submap submap;
			submap.m_id = submapIdx;
			submap.m_pose = source->T_world_origin;
			submap.m_tStamp =
			    source->odom_frames.empty() ? 0 : sec2nsec(source->odom_frames.back()->stamp);
			if (source->frame && source->frame->points)
			{
				submap.m_points.reserve(source->frame->size());
				for (size_t j = 0; j < source->frame->size(); ++j)
				{
					const Vector3f point = source->frame->points[j].head<3>().cast<float>();
					if (point.allFinite())
					{
						submap.m_points.push_back(point);
					}
				}
			}
			m_submapPoints += submap.m_points.size();
			submaps.push_back(std::move(submap));
		}
		if (m_pSubmapStreamout)
		{
			m_pSubmapStreamout->set(submaps, m_session, m_tSubmapUpdated);
		}
	}

	void w_GLIM::collectMapPoints(vector<GEOMETRY_POINT> &points, size_t limit, bool includeLive,
	                              uint64_t tStamp)
	{
		size_t total = 0;
		for (const auto &submap : m_submaps)
		{
			if (submap->frame)
			{
				total += submap->frame->size();
			}
		}
		if (includeLive)
		{
			for (const auto &live : m_liveFrames)
			{
				if (live.m_preview->frame)
				{
					total += live.m_preview->frame->size();
				}
			}
		}
		const size_t stride =
		    limit ? std::max(static_cast<size_t>(1), (total + limit - 1) / limit) : 1;
		points.clear();
		points.reserve(limit ? std::min(total, limit) : total);
		size_t offset = 0;
		for (const auto &submap : m_submaps)
		{
			append(submap->frame, submap->T_world_origin, Vector3f(0.65f, 0.82f, 0.95f),
			       stride, offset, points, tStamp);
		}
		if (!includeLive)
		{
			return;
		}
		const Isometry3d correction = mapCorrection();
		for (auto &live : m_liveFrames)
		{
			// The fixed-lag smoother revises active poses on every insertion.
			// Follow those revisions immediately without retaining backend raw clouds.
			if (auto source = live.m_source.lock())
			{
				live.m_preview->T_world_imu = source->T_world_imu;
				live.m_preview->T_world_lidar = source->T_world_lidar;
				live.m_preview->frame_id = source->frame_id;
			}
			append(live.m_preview->frame, correction * live.m_preview->T_world_sensor(),
			       Vector3f(0.3f, 0.95f, 0.7f),
			       stride, offset, points, tStamp);
		}
	}

}
