// Created on: June 21, 2019
// Author: yankai
#include "d_BBoxStream.h"

namespace kai
{

	d_BBoxStream::d_BBoxStream()
	{
		clear(m_nBuf);
	}

	d_BBoxStream::~d_BBoxStream()
	{
	}

	bool d_BBoxStream::loadConfig(void)
	{
		IF_F(!this->d_DataObjStream::loadConfig());
		std::unique_lock lock(m_sMutex);
		json &config = *m_pJ;

		jKv(config, "nBuf", m_nBuf);
		jKv<float>(config, "vContainerDim", m_vContainerDim);

		lock.unlock();
		return clear(m_nBuf);
	}

	bool d_BBoxStream::saveConfig(bool bExport)
	{
		IF_F(!this->d_DataObjStream::saveConfig(false));
		{
			std::shared_lock lock(m_sMutex);
			json &config = *m_pJ;
			config["nBuf"] = m_nBuf;
			config["vContainerDim"] = {m_vContainerDim[0], m_vContainerDim[1], m_vContainerDim[2]};
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool d_BBoxStream::clear(size_t nBuf)
	{
		std::unique_lock lock(m_sMutex);

		IF_F((nBuf > std::numeric_limits<int>::max()));
		if (nBuf > 0)
		{
			m_nBuf = nBuf;
		}

		IF_F(m_nBuf <= 0);

		m_vElement.resize(m_nBuf);
		for (BBOX_OBJ &b : m_vElement)
		{
			b.clear();
		}

		m_iBset = 0;
		// Keep the timestamp watermark so existing readers survive a clear.
		updateTstamp();

		return true;
	}

	void d_BBoxStream::setContainerDim(const Vector3f &vDim)
	{
		std::unique_lock lock(m_sMutex);
		m_vContainerDim = vDim;
	}

	Vector3f d_BBoxStream::getContainerDim(void)
	{
		std::shared_lock lock(m_sMutex);
		return m_vContainerDim;
	}

}
