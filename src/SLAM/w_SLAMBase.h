// w_SLAMBase.h
// Created on: Nov 12, 2024
// Author: yankai

#ifndef OPENKAI_SLAM_W_SLAM_BASE_H
#define OPENKAI_SLAM_W_SLAM_BASE_H

#include "../Navigation/w_NavBase.h"
#include "../DataObject/d_IMUStream.h"
#include "../DataObject/d_PCLFrame.h"
#include "../Protocol/w_JSONBase.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <vector>

namespace kai
{
	class w_SLAMBase : public w_NavBase
	{
	public:
		w_SLAMBase();
		virtual ~w_SLAMBase() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void stop(void) override;
		bool check(void) override;
		void console(void *pConsole) override;

		virtual bool startTracking(void); // new session; no-op if already active
		virtual bool bTracking(void);
		virtual void stopTracking(void); // retains the last pose
		virtual void reset(void);        // stops and clears the pose and session

	protected:
		// Backend hooks run under m_mtxSLAM, including calls from the worker.
		virtual bool startSLAM(void);
		virtual void stopSLAM(void);
		virtual void resetSLAM(void);
		virtual void updateSLAM(void);
		virtual bool validInputPoint(const GEOMETRY_POINT &point) const;

		bool readPointCloud(vector<GEOMETRY_POINT> &points, uint64_t &stamp);
		bool readIMU(Vector3d &acc, Vector3d &gyro, uint64_t &stamp);
		bool publishPose(const Isometry3d &pose, float confidence);
		// Give pending controls/status a turn between expensive SLAM frames.
		std::unique_lock<std::mutex> lockSLAM(void);

		std::mutex m_mtxSLAM;
		std::atomic_uint m_controlWaiters{0};
		d_PCLFrame *m_pPCLin = nullptr;
		uint64_t m_tPointInput = 0; // publication clock, independent of sensor time
		uint64_t m_tPointRead = 0;
		uint64_t m_tPointCursor = 0; // latest consumed point capture time
		uint64_t m_tPointNewest = 0; // most recent valid arrival, for clock resets
		uint64_t m_scanDurationMs = 0; // zero consumes each published frame immediately
		d_IMUStream *m_pIMUin = nullptr;
		std::deque<d_IMUStream::IMU_DATA> m_dqGyro;
		std::deque<d_IMUStream::IMU_DATA> m_dqAcc;
		bool m_bIMUBatch = false;
		uint64_t m_tStampLastGyro = 0; // last consumed gyro sample
		uint64_t m_tStampLastAcc = 0;  // latest observed acceleration sample
		uint64_t m_tStampLatestGyro = 0; // includes samples waiting for acceleration
		size_t m_iGyro = 0;
		size_t m_iAcc = 0;
		uint64_t m_tStampLastFrame = 0;
		uint64_t m_tStampLastIMU = 0;
		std::atomic_bool m_bTracking{false};
		bool m_bAutoStart = true;
		string m_slamError;

	private:
		void stopTrackingLocked(void);
		void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			static_cast<w_SLAMBase *>(pInstance)->update();
			return nullptr;
		}
	};
}
#endif
