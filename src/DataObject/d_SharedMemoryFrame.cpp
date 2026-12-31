// d_SharedMemoryFrame.cpp
// Created on: Sept 20, 2022
// Author: yankai

#include "d_SharedMemoryFrame.h"

namespace kai
{

	d_SharedMemoryFrame::d_SharedMemoryFrame()
	{
	}

	d_SharedMemoryFrame::~d_SharedMemoryFrame()
	{
		close();
	}

	bool d_SharedMemoryFrame::loadConfig(void)
	{
		IF_F(!this->Base::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "shmName", m_shmName);
		jKv(config, "nB", m_nB);
		jKv(config, "bWriter", m_bWriter);

		IF_F(!open());

		return true;
	}

	bool d_SharedMemoryFrame::saveConfig(bool bExport)
	{
		IF_F(!Base::saveConfig(false));

		json &config = *m_pJ;
		config["shmName"] = m_shmName;
		config["nB"] = m_nB;
		config["bWriter"] = m_bWriter;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool d_SharedMemoryFrame::open(void)
	{
		OPENKAI_RETURN_IF(m_bOpened, true);

		if (m_bWriter)
		{
			m_fd = shm_open(m_shmName.c_str(), O_CREAT | O_RDWR, 0666);
			IF_F(m_fd == 0);

			ftruncate(m_fd, m_nB);
			m_pB = mmap(0, m_nB, PROT_WRITE, MAP_SHARED, m_fd, 0);
		}
		else
		{
			m_fd = shm_open(m_shmName.c_str(), O_RDONLY, 0666);
			IF_F(m_fd == 0);

			m_pB = mmap(0, m_nB, PROT_READ, MAP_SHARED, m_fd, 0);
		}

		m_bOpened = true;
		return true;
	}

	void d_SharedMemoryFrame::close(void)
	{
		IF_(!m_bOpened);

		m_bOpened = false;
		m_pB = nullptr;

		if (!m_bWriter)
		{
			// shm_unlink(m_shmName.c_str());
		}
	}

	void d_SharedMemoryFrame::set(uint8_t *pB, int nB, uint64_t tStamp)
	{
		NULL_(pB);

		// TODO

		updateTstamp(tStamp);
	}

	uint64_t d_SharedMemoryFrame::get(uint8_t *pB, int nB)
	{
		OPENKAI_RETURN_IF_NULL(pB, 0);

		// TODO

		return getTstamp();
	}

}
