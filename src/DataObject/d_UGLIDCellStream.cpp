// d_UGLIDCellStream.cpp
// Created on: Sep 28, 2026
// Author: yankai

#include "d_UGLIDCellStream.h"

namespace kai
{

	d_UGLIDCellStream::d_UGLIDCellStream()
	{
		clear(m_nBuf);
	}

	d_UGLIDCellStream::~d_UGLIDCellStream()
	{
	}

	void d_UGLIDCellStream::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjStream::console(pConsole);
	}

	bool d_UGLIDCellStream::loadConfig(void)
	{
		IF_F(!this->d_DataObjStream::loadConfig());
		std::unique_lock lock(m_sMutex);
		json &config = *m_pJ;

		jKv(config, "nBuf", m_nBuf);

		lock.unlock();
		return clear(m_nBuf);
	}

	bool d_UGLIDCellStream::saveConfig(bool bExport)
	{
		IF_F(!this->d_DataObjStream::saveConfig(false));
		{
			std::shared_lock lock(m_sMutex);
			json &config = *m_pJ;
			config["nBuf"] = m_nBuf;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool d_UGLIDCellStream::clear(size_t nBuf)
	{
		std::unique_lock lock(m_sMutex);

		IF_F((nBuf > std::numeric_limits<int>::max()));
		if (nBuf > 0)
		{
			m_nBuf = nBuf;
		}

		IF_F(m_nBuf <= 0);

		m_vElement.resize(m_nBuf);
		for (UGLID_CELL_T &c : m_vElement)
		{
			c.clear();
		}

		m_iBset = 0;
		updateTstamp();

		return true;
	}

}
