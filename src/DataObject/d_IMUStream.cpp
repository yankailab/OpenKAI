// d_IMUStream.cpp
// Created on: Sep 28, 2026
// Author: yankai

#include "d_IMUStream.h"

namespace kai
{

	d_IMUStream::d_IMUStream()
	{
	}

	d_IMUStream::~d_IMUStream()
	{
	}

	void d_IMUStream::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjBase::console(pConsole);
	}

	bool d_IMUStream::loadConfig(void)
	{
		IF_F(!this->d_DataObjBase::loadConfig());
		json &config = *m_pJ;

		jKv(config, "nBuf", m_nBuf);

		return true;
	}

	bool d_IMUStream::saveConfig(bool bExport)
	{
		IF_F(!this->d_DataObjBase::saveConfig(false));

		json &config = *m_pJ;
		config["nBuf"] = m_nBuf;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void d_IMUStream::addGyro(const Vector3f &value, uint64_t tStamp)
	{
		if (!tStamp || !value.allFinite())
		{
			return;
		}

		std::unique_lock lock(m_sMutex);
		m_dqGyro.push_back({tStamp, value});

		while (m_dqGyro.size() > m_nBuf)
		{
			m_dqGyro.pop_front();
		}

		updateTstamp(tStamp);
	}

	void d_IMUStream::addAcc(const Vector3f &value, uint64_t tStamp)
	{
		if (!tStamp || !value.allFinite())
		{
			return;
		}

		std::unique_lock lock(m_sMutex);
		m_dqAcc.push_back({tStamp, value});

		while (m_dqAcc.size() > m_nBuf)
		{
			m_dqAcc.pop_front();
		}

		updateTstamp(tStamp);
	}

	void d_IMUStream::clear()
	{
		std::unique_lock lock(m_sMutex);
		m_dqGyro.clear();
		m_dqAcc.clear();
		updateTstamp();
	}

	uint64_t d_IMUStream::get(std::deque<IMU_DATA> &gyro, std::deque<IMU_DATA> &acc)
	{
		std::shared_lock lock(m_sMutex);
		gyro = m_dqGyro;
		acc = m_dqAcc;
		return getTstamp();
	}

}
