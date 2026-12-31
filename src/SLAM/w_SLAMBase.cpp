// w_SLAMBase.cpp
// Created on: Nov 12, 2024
// Author: yankai

#include "w_SLAMBase.h"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace kai
{
	w_SLAMBase::w_SLAMBase()
	{
		m_tConfidenceTimeoutNs = kNsPerSec;
	}

	w_SLAMBase::~w_SLAMBase()
	{
		// Derived backends must also join before destroying their own resources.
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_SLAMBase::loadConfig(void)
	{
		IF_F(!w_NavBase::loadConfig());
		const json &config = *m_pJ;
		jKv(config, "bAutoStart", m_bAutoStart);
		jKv(config, "scanDurationMs", m_scanDurationMs);
		IF_Le_F(m_scanDurationMs > std::numeric_limits<uint64_t>::max() / kNsPerMs,
		        "SLAM scanDurationMs exceeds the supported duration");
		return true;
	}

	bool w_SLAMBase::saveConfig(bool bExport)
	{
		IF_F(!w_NavBase::saveConfig(false));

		json &config = *m_pJ;
		config["bAutoStart"] = m_bAutoStart;
		config["scanDurationMs"] = m_scanDurationMs;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SLAMBase::link(InstanceMgr *pM)
	{
		IF_F(!w_NavBase::link(pM));
		const json &config = *m_pJ;
		string instanceName;
		jKv(config, "d_PCLFrameIn", instanceName);
		m_pPCLin = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pPCLin, "Cannot find d_PCLFrameIn: " + instanceName);

		instanceName.clear();
		jKv(config, "d_IMUStreamIn", instanceName);
		m_pIMUin =
		    instanceName.empty()
		        ? nullptr
		        : dynamic_cast<d_IMUStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pIMUin, "Cannot find d_IMUStreamIn: " + instanceName);
		return true;
	}

	bool w_SLAMBase::start(void)
	{
		IF_F(!check());
		IF_F(m_bAutoStart && !startTracking());
		if (!m_pT->startThread(getUpdate, this))
		{
			stopTracking();
			return false;
		}
		return true;
	}

	void w_SLAMBase::stop(void)
	{
		if (m_pT)
		{
			m_pT->join();
		}
		stopTracking();
	}

	bool w_SLAMBase::check(void)
	{
		return m_pPCLin && w_NavBase::check();
	}

	void w_SLAMBase::console(void *pConsole)
	{
		NULL_(pConsole);
		w_NavBase::console(pConsole);
		static_cast<w_Console *>(pConsole)->addMsg(
		    bTracking() ? "SLAM session active" : "SLAM session stopped");
	}

	bool w_SLAMBase::startTracking(void)
	{
		auto lock = lockSLAM();
		OPENKAI_RETURN_IF(m_bTracking, true);
		IF_F(!check());
		m_tStampLastFrame = 0;
		m_tPointInput = 0;
		m_tPointRead = m_tPointCursor = m_tPointNewest = 0;
		m_dqGyro.clear();
		m_dqAcc.clear();
		m_bIMUBatch = false;
		m_tStampLastGyro = 0;
		m_tStampLatestGyro = 0;
		m_tStampLastAcc = 0;
		m_iGyro = 0;
		m_iAcc = 0;
		m_slamError.clear();
		m_tStampLastIMU = 0;
		setConfidence(0.0f);
		try
		{
			if (!startSLAM())
			{
				m_slamError =
				    "Cannot initialize SLAM; check the backend log and sensor configuration";
				resetSLAM();
				return false;
			}
			m_bTracking = true;
			return true;
		}
		catch (const std::exception &cause)
		{
			LOG_E(string("Cannot start SLAM: ") + cause.what());
			m_slamError = cause.what();
			resetSLAM();
			return false;
		}
	}

	bool w_SLAMBase::bTracking(void)
	{
		return m_bTracking.load();
	}

	void w_SLAMBase::stopTracking(void)
	{
		auto lock = lockSLAM();
		stopTrackingLocked();
	}

	void w_SLAMBase::reset(void)
	{
		auto lock = lockSLAM();
		stopTrackingLocked();
		resetSLAM();
		m_tStampLastFrame = 0;
		m_tStampLastIMU = 0;
		m_tPointInput = 0;
		m_tPointRead = m_tPointCursor = m_tPointNewest = 0;
		m_dqGyro.clear();
		m_dqAcc.clear();
		m_bIMUBatch = false;
		m_tStampLastGyro = 0;
		m_tStampLatestGyro = 0;
		m_tStampLastAcc = 0;
		m_iGyro = 0;
		m_iAcc = 0;
		m_slamError.clear();
		if (m_pTf)
		{
			m_pTf->setTranslation(Vector3d::Zero());
			m_pTf->setRotation(Quaterniond::Identity(), true);
		}
	}

	bool w_SLAMBase::startSLAM(void)
	{
		return false;
	}

	void w_SLAMBase::stopSLAM(void)
	{
	}

	void w_SLAMBase::resetSLAM(void)
	{
	}

	void w_SLAMBase::updateSLAM(void)
	{
	}

	bool w_SLAMBase::validInputPoint(const GEOMETRY_POINT &point) const
	{
		return point.m_tStamp && point.m_vP.allFinite();
	}

	bool w_SLAMBase::readPointCloud(vector<GEOMETRY_POINT> &points, uint64_t &stamp)
	{
		if (!m_pPCLin || m_pPCLin->getTstamp() == m_tPointInput)
		{
			return false;
		}
		const uint64_t now = getTns();
		const uint64_t duration = m_scanDurationMs * kNsPerMs;
		if (m_tPointRead && now >= m_tPointRead && now - m_tPointRead < duration)
		{
			return false;
		}
		// Epoch detection below needs retained points in arrival order.
		const uint64_t published = m_pPCLin->get(points, 0);
		if (published == m_tPointInput)
		{
			return false;
		}
		m_tPointInput = published;
		m_tPointRead = now;
		points.erase(std::remove_if(points.begin(), points.end(),
		                            [this](const GEOMETRY_POINT &point)
		                            {
			                            return !validInputPoint(point);
		                            }), points.end());

		// Clears and invalid samples cannot advance the estimator's capture clock.
		if (points.empty())
		{
			return false;
		}
		// Retained history can still contain the previous epoch's larger stamps.
		// Inspect the newest arrival before sorting; allow short packet reordering.
		const uint64_t newest = points.back().m_tStamp;
		if (newest < m_tPointNewest && m_tPointNewest - newest >= kNsPerSec)
		{
			throw std::runtime_error("Point-cloud clock reset; restart SLAM tracking");
		}
		m_tPointNewest = newest;
		// A restarted session may see both epochs in the ring until the old
		// entries are overwritten. Only the suffix after the last reset belongs
		// to the current sensor epoch.
		auto epoch = points.begin();
		for (auto point = points.begin() + 1; point != points.end(); ++point)
		{
			const uint64_t previous = (point - 1)->m_tStamp;
			if (point->m_tStamp < previous && previous - point->m_tStamp >= kNsPerSec)
			{
				epoch = point;
			}
		}
		points.erase(points.begin(), epoch);
		const uint64_t latest =
		    std::max_element(points.begin(), points.end(),
		                     [](const GEOMETRY_POINT &left, const GEOMETRY_POINT &right)
		                     {
			                     return left.m_tStamp < right.m_tStamp;
		                     })
		        ->m_tStamp;
		const uint64_t from = duration && latest > duration ? latest - duration : 0;
		points.erase(std::remove_if(points.begin(), points.end(),
		                            [this, from](const GEOMETRY_POINT &point)
		                            {
			                 return point.m_tStamp <= m_tPointCursor || point.m_tStamp < from;
		                            }),
		    points.end());
		if (points.empty())
		{
			return false;
		}
		// Every poll consumes fresh points, optionally from a scan-sized window.
		// Capture time anchors deskewing; the stream's host timestamp is only a
		// change notification. Keep equal-time returns together in stable order.
		std::stable_sort(points.begin(), points.end(),
		                 [](const GEOMETRY_POINT &left, const GEOMETRY_POINT &right)
		                 {
			                 return left.m_tStamp < right.m_tStamp;
		                 });
		stamp = points.front().m_tStamp;
		m_tPointCursor = points.back().m_tStamp;
		m_tStampLastFrame = stamp;
		return true;
	}

	bool w_SLAMBase::readIMU(Vector3d &acc, Vector3d &gyro, uint64_t &stamp)
	{
		if (!m_pIMUin)
		{
			return false;
		}

		if (!m_bIMUBatch)
		{
			// Copy history once per batch. The two sensor channels can arrive
			// separately with equal capture times, so inspect both histories.
			m_pIMUin->get(m_dqGyro, m_dqAcc);
			if ((!m_dqGyro.empty() && m_dqGyro.back().m_tCaptureNs < m_tStampLatestGyro) ||
			    (!m_dqAcc.empty() && m_dqAcc.back().m_tCaptureNs < m_tStampLastAcc))
			{
				throw std::runtime_error("IMU clock reset; restart SLAM tracking");
			}

			m_iGyro = 0;
			m_iAcc = 0;
			if (!m_dqAcc.empty())
			{
				m_tStampLastAcc = m_dqAcc.back().m_tCaptureNs;
			}
			if (!m_dqGyro.empty())
			{
				m_tStampLatestGyro = m_dqGyro.back().m_tCaptureNs;
			}
			while (m_iGyro < m_dqGyro.size() && m_dqGyro[m_iGyro].m_tCaptureNs <= m_tStampLastGyro)
			{
				++m_iGyro;
			}
			m_bIMUBatch = true;
		}

		// Accelerometers and gyroscopes can run at different rates (for example
		// 100/200 Hz). Preserve each gyro sample and interpolate acceleration
		// at its capture time, retaining both bracketing samples across batches.
		constexpr uint64_t kMaxAccGapNs = 100 * kNsPerMs;
		while (m_iGyro < m_dqGyro.size() && m_iAcc < m_dqAcc.size())
		{
			const auto &gyroSample = m_dqGyro[m_iGyro];
			if (gyroSample.m_tCaptureNs <= m_tStampLastGyro)
			{
				++m_iGyro;
				continue;
			}
			while (m_iAcc + 1 < m_dqAcc.size() && m_dqAcc[m_iAcc + 1].m_tCaptureNs <= gyroSample.m_tCaptureNs)
			{
				++m_iAcc;
			}
			const auto &before = m_dqAcc[m_iAcc];
			if (gyroSample.m_tCaptureNs < before.m_tCaptureNs)
			{
				// No earlier accelerometer sample remains in the bounded history.
				m_tStampLastGyro = gyroSample.m_tCaptureNs;
				++m_iGyro;
				continue;
			}
			if (gyroSample.m_tCaptureNs == before.m_tCaptureNs)
			{
				acc = before.m_value.cast<double>();
			}
			else
			{
				// Wait for the next acceleration callback; never extrapolate or
				// consume this gyro sample while its upper bracket is missing.
				if (m_iAcc + 1 == m_dqAcc.size())
				{
					break;
				}
				const auto &after = m_dqAcc[m_iAcc + 1];
				const uint64_t interval = after.m_tCaptureNs - before.m_tCaptureNs;
				if (interval > kMaxAccGapNs)
				{
					m_tStampLastGyro = gyroSample.m_tCaptureNs;
					++m_iGyro;
					continue;
				}
				const double weight =
				    static_cast<double>(gyroSample.m_tCaptureNs - before.m_tCaptureNs) / static_cast<double>(interval);
				acc =
				    (1.0 - weight) * before.m_value.cast<double>() + weight * after.m_value.cast<double>();
			}

			m_tStampLastGyro = gyroSample.m_tCaptureNs;
			++m_iGyro;
			stamp = gyroSample.m_tCaptureNs;
			if (stamp < m_tStampLastIMU)
			{
				throw std::runtime_error("IMU clock reset; restart SLAM tracking");
			}
			if (stamp == m_tStampLastIMU)
			{
				continue;
			}
			m_tStampLastIMU = stamp;
			gyro = gyroSample.m_value.cast<double>();
			return true;
		}

		m_bIMUBatch = false;
		return false;
	}

	bool w_SLAMBase::publishPose(const Isometry3d &pose, float confidence)
	{
		if (!pose.matrix().allFinite() || !pose.linear().isUnitary(1e-3) ||
		    std::abs(pose.linear().determinant() - 1.0) > 1e-3)
		{
			setConfidence(0.0f);
			return false;
		}
		if (m_pTf)
		{
			m_pTf->setTranslation(pose.translation());
			m_pTf->setRotation(Quaterniond(pose.linear()), true);
		}
		setConfidence(confidence);
		return true;
	}

	std::unique_lock<std::mutex> w_SLAMBase::lockSLAM(void)
	{
		++m_controlWaiters;
		std::unique_lock<std::mutex> lock(m_mtxSLAM);
		--m_controlWaiters;
		return lock;
	}

	void w_SLAMBase::stopTrackingLocked(void)
	{
		setConfidence(0.0f);
		IF_(!m_bTracking.exchange(false));
		try
		{
			stopSLAM();
		}
		catch (const std::exception &cause)
		{
			LOG_E(string("Cannot finish SLAM: ") + cause.what());
			m_slamError = cause.what();
			resetSLAM();
		}
	}

	void w_SLAMBase::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			IF_CONT(m_controlWaiters.load() > 0);
			std::lock_guard<std::mutex> lock(m_mtxSLAM);
			IF_CONT(!m_pT->bRun() || !m_bTracking);
			try
			{
				updateSLAM();
			}
			catch (const std::exception &cause)
			{
				LOG_E(string("SLAM processing failed: ") + cause.what());
				m_slamError = cause.what();
				m_bTracking = false;
				setConfidence(0.0f);
				resetSLAM();
			}
		}
	}
}
