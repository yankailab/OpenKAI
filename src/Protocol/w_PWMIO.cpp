#include "w_PWMIO.h"

namespace kai
{
	w_PWMIO::w_PWMIO()
	{
	}

	w_PWMIO::~w_PWMIO()
	{
	}

	bool w_PWMIO::loadConfig(void)
	{
		IF_F(!this->w_ProtocolBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "nCr", m_nCr);
		jKv(config, "nCw", m_nCw);

		vector<int> vPWM;
		jKv(config, "vPWM", vPWM);
		for (size_t i = 0; i < vPWM.size(); i++)
		{
			if (i >= static_cast<size_t>(m_nCw))
			{
				break;
			}
			m_pCw[i].set(vPWM[i]);
		}

		return true;
	}

	bool w_PWMIO::saveConfig(bool bExport)
	{
		IF_F(!w_ProtocolBase::saveConfig(false));

		json &config = *m_pJ;
		config["nCr"] = m_nCr;
		config["nCw"] = m_nCw;
		config["vPWM"] = json::array();
		for (int i = 0; i < m_nCw && i < kPWMIOChannels; ++i)
		{
			config["vPWM"].push_back(m_pCw[i].m_raw);
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PWMIO::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);
		IF_F(!m_pT->startThread(getUpdateW, this));
		return m_pTr->startThread(getUpdateR, this);
	}

	void w_PWMIO::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ProtocolBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		if (!check())
		{
			pC->addMsg("d_BytePacketStream unavailable", 1);
			return;
		}

		string message = "ChanR: ";
		for (int i = 0; i < m_nCr; i++)
		{
			message += i2str(m_pCr[i].raw()) + " | ";
		}

		message += "ChanW: ";
		for (int i = 0; i < m_nCw; i++)
		{
			message += i2str(m_pCw[i].raw()) + " | ";
		}

		message += " nCMD=" + i2str(m_nCMDrecv);

		pC->addMsg(message, 1);
	}

	void w_PWMIO::set(int iChan, uint16_t value)
	{
		IF_(iChan > m_nCw);
		m_pCw[iChan].set(value);
	}

	uint16_t w_PWMIO::getRaw(int iChan)
	{
		OPENKAI_RETURN_IF(iChan > m_nCr, 0);
		return m_pCr[iChan].raw();
	}

	void w_PWMIO::send(void)
	{
		IF_(!check());

		uint8_t pB[256];
		pB[0] = kPBBegin;  // start mark
		pB[1] = 0; // cmd
		pB[2] = m_nCr * 2; // payload len

		int offset = 3;
		for (int i = 0; i < m_nCw; i++)
		{
			const uint16_t value = m_pCw[i].raw();
			pB[offset++] = (static_cast<uint8_t>(value & 0xFF));
			pB[offset++] = (static_cast<uint8_t>((value >> 8) & 0xFF));
		}

		NULL_(m_pBpStreamout);
		m_pBpStreamout->add({{vector<uint8_t>(pB, pB + kPBHeaderSize + m_nCw * 2), getTns()}});
	}

	void w_PWMIO::handleCMD(const PROTOCOL_CMD &cmd)
	{
		switch (cmd.m_cmd)
		{
		case kArduCmdHB:
			for (int i = 0; i < m_nCr; i++)
			{
				int iB = i * 2;
				if (iB >= cmd.m_nPayload)
				{
					break;
				}

				const uint16_t value =
				    *(reinterpret_cast<const uint16_t *>(&cmd.m_pB[kPBHeaderSize + iB]));
				m_pCr[i].set(value);
			}
			break;
		default:
			break;
		}
	}

	void w_PWMIO::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			send();
		}
	}

	void w_PWMIO::updateR(void)
	{
		PROTOCOL_CMD rCMD;
		rCMD.clear();

		while (m_pTr->bRun())
		{
			if (!readCMD(&rCMD))
			{
				m_pTr->autoFPS();
				continue;
			}

			handleCMD(rCMD);
			rCMD.clear();
			m_nCMDrecv++;
		}
	}

}
