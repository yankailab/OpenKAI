// d_IMUStream.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_IMU_STREAM_H
#define OPENKAI_DATA_OBJECT_D_IMU_STREAM_H

#include "d_DataObjBase.h"

#include <cstdint>
#include <deque>
#include <shared_mutex>

namespace kai
{
	class d_IMUStream : public d_DataObjBase
	{
	public:
		struct IMU_DATA
		{
			uint64_t m_tCaptureNs = 0; // capture timestamp in nanoseconds
			Vector3f m_value = Vector3f::Zero();
		};

		d_IMUStream();
		virtual ~d_IMUStream() override;
		void console(void *pConsole) override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport = false) override;

		void addGyro(const Vector3f &value, uint64_t tStamp);
		void addAcc(const Vector3f &value, uint64_t tStamp);
		// Drop both histories together when a sensor reconnects or resets its clock.
		void clear();
		uint64_t get(std::deque<IMU_DATA> &gyro, std::deque<IMU_DATA> &acc);

	private:
		uint32_t m_nBuf = 1000;

		std::deque<IMU_DATA> m_dqGyro;
		std::deque<IMU_DATA> m_dqAcc;
		std::shared_mutex m_sMutex;
	};

}
#endif
