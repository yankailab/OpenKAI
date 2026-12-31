// w_ADIOEBYTE.cpp
// Created on: Jan 7, 2024
// Author: yankai

#include "w_ADIOEBYTE.h"

namespace kai
{
	w_ADIOEBYTE::w_ADIOEBYTE()
	{
	}

	w_ADIOEBYTE::~w_ADIOEBYTE()
	{
		stop();
		close();
	}

	bool w_ADIOEBYTE::loadConfig(void)
	{
		IF_F(!this->w_ADIOBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "iID", m_iID);

		return true;
	}

	bool w_ADIOEBYTE::saveConfig(bool bExport)
	{
		IF_F(!w_ADIOBase::saveConfig(false));

		json &j = *m_pJ;
		j["iID"] = m_iID;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ADIOEBYTE::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ADIOBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "w_Modbus", n);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(n));
		NULL_F(m_pMB);

		return true;
	}

	bool w_ADIOEBYTE::open(void)
	{
		return true;
	}

	void w_ADIOEBYTE::close(void)
	{
	}

	bool w_ADIOEBYTE::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ADIOBase::check();
	}

	bool w_ADIOEBYTE::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_ADIOEBYTE::stop(void)
	{
		// Join even when the Modbus connection is unavailable.
		if (m_pT)
		{
			m_pT->join();
		}
	}

	void w_ADIOEBYTE::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			updateW();
			updateR();
		}
	}

	void w_ADIOEBYTE::updateW(void)
	{
		IF_(!check());

		for (size_t i = 0; i < m_vPort.size(); i++)
		{
			ADIO_PORT *pP = &m_vPort[i];
			IF_CONT(pP->m_type < adio_inout);

			if (pP->bDigital())
			{
				m_pMB->writeBit(m_iID, pP->m_addr, pP->writeD());
			}
			else
			{
				// m_pMB->writeBit(m_iID, pP->m_addr, pP->readD());
			}
		}
	}

	void w_ADIOEBYTE::updateR(void)
	{
		IF_(!check());

		for (size_t i = 0; i < m_vPort.size(); i++)
		{
			ADIO_PORT *pP = &m_vPort[i];
			IF_CONT(pP->m_type > adio_inout);

			if (pP->bDigital())
			{
				uint8_t b = 0;
				m_pMB->readInputBits(m_iID, pP->m_addr, 1, &b);
				pP->m_vR = (b) ? 1 : 0;
			}
			else
			{
				// m_pMB->writeBit(m_iID, pP->m_addr, pP->readD());
			}
		}
	}

	void w_ADIOEBYTE::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ADIOBase::console(pConsole);
	}

}
