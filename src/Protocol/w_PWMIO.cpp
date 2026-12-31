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
		const json &j = *m_pJ;

		jKv(j, "nCr", m_nCr);
		jKv(j, "nCw", m_nCw);

		vector<int> vPWM;
		jKv(j, "vPWM", vPWM);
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

		json &j = *m_pJ;
		j["nCr"] = m_nCr;
		j["nCw"] = m_nCw;
		j["vPWM"] = json::array();
		for (int i = 0; i < m_nCw && i < kPWMIOChannels; ++i)
		{
			j["vPWM"].push_back(m_pCw[i].m_raw);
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

	void w_PWMIO::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			send();
		}
	}

	void w_PWMIO::send(void)
	{
		IF_(!check());

		uint8_t pB[256];
		pB[0] = kPBBegin;  // start mark
		pB[1] = 0; // cmd
		pB[2] = m_nCr * 2; // payload len

		int j = 3;
		for (int i = 0; i < m_nCw; i++)
		{
			uint16_t v = m_pCw[i].raw();
			pB[j++] = (static_cast<uint8_t>(v & 0xFF));
			pB[j++] = (static_cast<uint8_t>((v >> 8) & 0xFF));
		}

		NULL_(m_pBpStreamout);
		m_pBpStreamout->add({{vector<uint8_t>(pB, pB + kPBHeaderSize + m_nCw * 2), getTns()}});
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

				uint16_t v = *(reinterpret_cast<const uint16_t *>(&cmd.m_pB[kPBHeaderSize + iB]));
				m_pCr[i].set(v);
			}
			break;
		default:
			break;
		}
	}

	void w_PWMIO::set(int iChan, uint16_t v)
	{
		IF_(iChan > m_nCw);
		m_pCw[iChan].set(v);
	}

	uint16_t w_PWMIO::getRaw(int iChan)
	{
		OPENKAI_RETURN_IF(iChan > m_nCr, 0);
		return m_pCr[iChan].raw();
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

		string m = "ChanR: ";
		for (int i = 0; i < m_nCr; i++)
		{
			m += i2str(m_pCr[i].raw()) + " | ";
		}

		m += "ChanW: ";
		for (int i = 0; i < m_nCw; i++)
		{
			m += i2str(m_pCw[i].raw()) + " | ";
		}

		m += " nCMD=" + i2str(m_nCMDrecv);

		pC->addMsg(m, 1);
	}

}
