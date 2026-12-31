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
		const json &config = *m_pJ;

		jKv(config, "iID", m_iID);

		return true;
	}

	bool w_ADIOEBYTE::saveConfig(bool bExport)
	{
		IF_F(!w_ADIOBase::saveConfig(false));

		json &config = *m_pJ;
		config["iID"] = m_iID;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ADIOEBYTE::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ADIOBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "w_Modbus", instanceName);
		m_pMB = static_cast<w_Modbus *>(pM->findModule(instanceName));
		NULL_F(m_pMB);

		return true;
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

	bool w_ADIOEBYTE::check(void)
	{
		NULL_F(m_pMB);
		IF_F(!m_pMB->bOpen());

		return this->w_ADIOBase::check();
	}

	void w_ADIOEBYTE::close(void)
	{
	}

	void w_ADIOEBYTE::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ADIOBase::console(pConsole);
	}

	bool w_ADIOEBYTE::open(void)
	{
		return true;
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

		for (size_t portIdx = 0; portIdx < m_vPort.size(); portIdx++)
		{
			ADIO_PORT *pP = &m_vPort[portIdx];
			IF_CONT(pP->m_type > adio_inout);

			if (pP->bDigital())
			{
				uint8_t byte = 0;
				m_pMB->readInputBits(m_iID, pP->m_addr, 1, &byte);
				pP->m_vR = (byte) ? 1 : 0;
			}
			else
			{
				// m_pMB->writeBit(m_iID, pP->m_addr, pP->readD());
			}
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

}
