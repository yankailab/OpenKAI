// w_ADIOBase.cpp
// Created on: Jan 6, 2024
// Author: yankai

#include "w_ADIOBase.h"

namespace kai
{

	w_ADIOBase::w_ADIOBase()
	{
	}

	w_ADIOBase::~w_ADIOBase()
	{
	}

	bool w_ADIOBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		m_vPort.clear();
		const json *pJP = jK(config, "ports");
		OPENKAI_RETURN_IF(!pJP || !pJP->is_array(), true);
		const json &jP = *pJP;

		for (auto it = jP.begin(); it != jP.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			ADIO_PORT port;
			port.clear();
			jKv(jEntry, "bDigital", port.m_bDigital);
			jKv(jEntry, "type", port.m_type);
			jKv(jEntry, "addr", port.m_addr);
			jKv(jEntry, "vW", port.m_vW);
			jKv(jEntry, "vR", port.m_vR);

			m_vPort.push_back(port);
		}

		return true;
	}

	bool w_ADIOBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		json &ports = config["ports"];
		if (!ports.is_array())
		{
			ports = json::array();
		}
		size_t iConfig = 0;
		for (const ADIO_PORT &port : m_vPort)
		{
			while (iConfig < ports.size() && !ports[iConfig].is_object())
			{
				++iConfig;
			}
			json &entry = ports[iConfig++];
			entry["bDigital"] = port.m_bDigital;
			entry["type"] = port.m_type;
			entry["addr"] = port.m_addr;
			entry["vW"] = port.m_vW;
			entry["vR"] = port.m_vR;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ADIOBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		return true;
	}

	void w_ADIOBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = (static_cast<w_Console *>(pConsole));
		string str;

		for (size_t portIdx = 0; portIdx < m_vPort.size(); portIdx++)
		{
			ADIO_PORT *pP = &m_vPort[portIdx];

			str = "addr = " + i2str(pP->m_addr);
			str += " | type = " + i2str(pP->m_type);

			if (pP->bDigital())
			{
				str += " | D | vW = " + i2str(pP->writeD() ? 1 : 0);
				str += " | vR = " + i2str(pP->readD() ? 1 : 0);
			}
			else
			{
				str += " | A | vW = " + f2str(pP->m_vW);
				str += " | vR = " + f2str(pP->readA());
			}

			str += " |";
			pC->addMsg(str);
		}
	}

	bool w_ADIOBase::writeD(int iPort, bool value)
	{
		IF_F(iPort < 0 || static_cast<size_t>(iPort) >= m_vPort.size());

		return m_vPort[iPort].writeD(value);
	}

	bool w_ADIOBase::readD(int iPort)
	{
		IF_F(iPort < 0 || static_cast<size_t>(iPort) >= m_vPort.size());

		return m_vPort[iPort].readD();
	}

	bool w_ADIOBase::writeA(int iPort, float value)
	{
		IF_F(iPort < 0 || static_cast<size_t>(iPort) >= m_vPort.size());

		return m_vPort[iPort].writeA(value);
	}

	float w_ADIOBase::readA(int iPort)
	{
		IF_F(iPort < 0 || static_cast<size_t>(iPort) >= m_vPort.size());

		return m_vPort[iPort].readA();
	}

	void w_ADIOBase::updateW(void)
	{
	}

	void w_ADIOBase::updateR(void)
	{
	}

}
