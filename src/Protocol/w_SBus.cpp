#include "w_SBus.h"

namespace kai
{
	w_SBus::w_SBus()
	{
		m_frame.clear();
	}

	w_SBus::~w_SBus()
	{
	}

	bool w_SBus::loadConfig(void)
	{
		IF_F(!this->w_ProtocolBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "bSender", m_bSender);
		jKv(config, "timeOutNsec", m_frame.m_timeOutNsec);
		jKv(config, "bRawSbus", m_bRawSbus);
		m_frame.m_nBframe = (m_bRawSbus) ? 25 : kSBusBufferSize;

		Vector3i vRawRC = Vector3i::Zero();
		vRawRC.setZero();
		jKv<int>(config, "vRawRC", vRawRC);
		for (int i = 0; i < kSBusChannels; i++)
		{
			RC_CHANNEL *pC = &m_frame.m_pRC[i];
			pC->m_iChan = i;
			pC->m_rawL = vRawRC.x();
			pC->m_rawM = vRawRC.y();
			pC->m_rawH = vRawRC.z();
			pC->update();
		}

		return true;
	}

	bool w_SBus::saveConfig(bool bExport)
	{
		IF_F(!w_ProtocolBase::saveConfig(false));

		json &config = *m_pJ;
		config["bSender"] = m_bSender;
		config["timeOutNsec"] = m_frame.m_timeOutNsec;
		config["bRawSbus"] = m_bRawSbus;
		config["vRawRC"] = {m_frame.m_pRC[0].m_rawL, m_frame.m_pRC[0].m_rawM,
		                    m_frame.m_pRC[0].m_rawH};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SBus::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ProtocolBase::link(pM));

		return true;
	}

	bool w_SBus::start(void)
	{
		if (m_bSender)
		{
			NULL_F(m_pT);
			IF_F(!m_pT->startThread(getUpdateW, this));
		}
		else
		{
			NULL_F(m_pTr);
			IF_F(!m_pTr->startThread(getUpdateR, this));
		}

		return true;
	}

	bool w_SBus::check(void)
	{
		return this->w_ProtocolBase::check();
	}

	void w_SBus::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ProtocolBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg(check() ? "d_BytePacketStream linked" : "d_BytePacketStream unavailable");

		pC->addMsg("Raw: " + i2str(m_frame.m_pRC[0].raw()) + "|" + i2str(m_frame.m_pRC[1].raw()) +
		           "|" + i2str(m_frame.m_pRC[2].raw()) + "|" + i2str(m_frame.m_pRC[3].raw()) + "|" +
		           i2str(m_frame.m_pRC[4].raw()) + "|" + i2str(m_frame.m_pRC[5].raw()) + "|" +
		           i2str(m_frame.m_pRC[6].raw()) + "|" + i2str(m_frame.m_pRC[7].raw()) + "|" +
		           i2str(m_frame.m_pRC[8].raw()) + "|" + i2str(m_frame.m_pRC[9].raw()) + "|" +
		           i2str(m_frame.m_pRC[10].raw()) + "|" + i2str(m_frame.m_pRC[11].raw()) + "|" +
		           i2str(m_frame.m_pRC[12].raw()) + "|" + i2str(m_frame.m_pRC[13].raw()) + "|" +
		           i2str(m_frame.m_pRC[14].raw()) + "|" + i2str(m_frame.m_pRC[15].raw()));

		pC->addMsg("v: " + f2str(m_frame.m_pRC[0].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[1].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[2].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[3].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[4].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[5].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[6].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[7].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[8].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[9].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[10].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[11].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[12].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[13].normalizedValue(), 2) +
		           "|" +
		           f2str(m_frame.m_pRC[14].normalizedValue(), 2) + "|" +
		           f2str(m_frame.m_pRC[15].normalizedValue(), 2));

		if (m_frame.bFailSafe())
		{
			pC->addMsg("FailSafe");
		}
	}

	uint16_t w_SBus::raw(int iChan)
	{
		OPENKAI_RETURN_IF(iChan >= kSBusChannels, 0);

		return m_frame.m_pRC[iChan].raw();
	}

	float w_SBus::channelValue(int iChan)
	{
		OPENKAI_RETURN_IF(iChan >= kSBusChannels, 0);

		return m_frame.m_pRC[iChan].normalizedValue();
	}

	void w_SBus::send(void)
	{
		IF_(!check());
	}

	bool w_SBus::readSbus(SBUS_FRAME *pF)
	{
		IF_F(!check());
		NULL_F(pF);

		uint8_t byte;
		while (readByte(&byte))
		{
			const bool bComplete = pF->input(byte);

			IF_CONT(!bComplete);

			OPENKAI_RETURN_IF(m_bRawSbus, true);
			OPENKAI_RETURN_IF(pF->bChecksum(), true);

			pF->clear();
			continue;
		}

		return false;
	}

	void w_SBus::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			send();
		}
	}

	void w_SBus::updateR(void)
	{
		while (m_pTr->bRun())
		{
			if (!readSbus(&m_frame))
			{
				m_pTr->autoFPS();
				continue;
			}

			if (m_bRawSbus)
			{
				m_frame.decodeRaw();
			}
			else
			{
				m_frame.decode();
			}

			m_frame.m_tLastRecv = getTns();
			m_frame.clear();
		}
	}

}
