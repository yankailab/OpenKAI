// w_RTCMCast.cpp
// Created on: Jun 3, 2020
// Author: yankai

#include "w_RTCMCast.h"

namespace kai
{

	w_RTCMCast::w_RTCMCast()
	{
	}

	w_RTCMCast::~w_RTCMCast()
	{
	}

	bool w_RTCMCast::loadConfig(void)
	{
		IF_F(!this->w_ProtocolBase::loadConfig());
		const json &config = *m_pJ;

		m_vMsg.clear();
		const json *pJM = jK(config, "rtcmMsg");
		OPENKAI_RETURN_IF(!pJM || !pJM->is_object(), true);
		const json &jM = *pJM;

		for (auto it = jM.begin(); it != jM.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			double ieSendSec = 1.0;
			jKv(jEntry, "ieSendSec", ieSendSec);
			double tOutSec = 10.0;
			jKv(jEntry, "tOutSec", tOutSec);

			RTCM_MSG message;
			message.m_configKey = it.key();
			message.init(sec2nsec(ieSendSec), sec2nsec(tOutSec));
			jKv(jEntry, "id", message.m_msgID);
			jKv(jEntry, "bSendOnceOnly", message.m_bSendOnceOnly);

			m_vMsg.push_back(message);
		}

		return true;
	}

	bool w_RTCMCast::saveConfig(bool bExport)
	{
		IF_F(!w_ProtocolBase::saveConfig(false));

		json &config = *m_pJ;
		json &rtcmMsg = config["rtcmMsg"];
		if (!rtcmMsg.is_object())
		{
			rtcmMsg = json::object();
		}
		for (size_t msgIdx = 0; msgIdx < m_vMsg.size(); ++msgIdx)
		{
			RTCM_MSG &entry = m_vMsg[msgIdx];
			if (entry.m_configKey.empty())
			{
				entry.m_configKey = std::to_string(msgIdx);
				while (rtcmMsg.contains(entry.m_configKey))
				{
					entry.m_configKey += "_";
				}
			}
			json &value = rtcmMsg[entry.m_configKey];
			if (!value.is_object())
			{
				value = json::object();
			}
			value["ieSendSec"] = static_cast<double>(entry.m_ieSend.m_tInterval) / kNsPerSec;
			value["tOutSec"] = static_cast<double>(entry.m_tOutRecv.m_tOut) / kNsPerSec;
			value["id"] = entry.m_msgID;
			value["bSendOnceOnly"] = entry.m_bSendOnceOnly;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_RTCMCast::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ProtocolBase::link(pM));
		NULL_F(m_pBpStreamin);
		NULL_F(m_pBpStreamout);

		return true;
	}

	bool w_RTCMCast::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);
		IF_F(!m_pT->startThread(getUpdateW, this));
		return m_pTr->startThread(getUpdateR, this);
	}

	bool w_RTCMCast::check(void)
	{
		NULL_F(m_pBpStreamin);
		NULL_F(m_pBpStreamout);

		return this->w_ProtocolBase::check();
	}

	void w_RTCMCast::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ProtocolBase::console(pConsole);

		const uint64_t tNow = getTns();

		w_Console *pC = static_cast<w_Console *>(pConsole);
		for (RTCM_MSG &m : m_vMsg)
		{
			RTCM_MSG *pM = &m;
			pC->addMsg("msgID: " + i2str(pM->m_msgID) + ", nB=" + i2str(pM->m_nB) +
			           ", nRecv=" + i2str(pM->m_nRecv) + ", tIntSec=" + f2str(pM->m_tIntSec, 2) +
			           ", bTout=" + i2str(pM->m_tOutRecv.bTout(tNow)));
		}
	}

	void w_RTCMCast::sendMsg(void)
	{
		IF_(!check());

		const uint64_t tNow = getTns();

		for (size_t msgIdx = 0; msgIdx < m_vMsg.size(); msgIdx++)
		{
			RTCM_MSG *pM = &m_vMsg[msgIdx];
			const uint64_t tLr = pM->m_tLastRecv;

			IF_CONT(pM->m_tLastRecv == 0);

			if (pM->m_tLastSent != tLr)
			{
				m_pBpStreamout->add({{vector<uint8_t>(pM->m_pB, pM->m_pB + pM->m_nB), getTns()}});

				pM->m_tLastSent = tLr;
				pM->m_ieSend.reset(tNow);
				continue;
			}

			IF_CONT(pM->m_bSendOnceOnly);

			IF_CONT(pM->m_tOutRecv.bTout(tNow));
			IF_CONT(!pM->m_ieSend.update(tNow, false));
			m_pBpStreamout->add({{vector<uint8_t>(pM->m_pB, pM->m_pB + pM->m_nB), getTns()}});

			pM->m_tLastSent = tLr;
			pM->m_ieSend.reset(tNow);
		}
	}

	bool w_RTCMCast::readMsg(RTCM_MSG *pMsg)
	{
		IF_F(!check());
		NULL_F(pMsg);

		uint8_t byte;
		while (readByte(&byte))
		{
			OPENKAI_RETURN_IF(pMsg->input(byte), true);
		}

		return false;
	}

	void w_RTCMCast::handleMsg(const RTCM_MSG &msg)
	{
		const uint64_t tNow = getTns();

		for (size_t i = 0; i < m_vMsg.size(); i++)
		{
			RTCM_MSG *pM = &m_vMsg[i];
			IF_CONT(pM->m_msgID != msg.m_msgID);

			pM->updateTo(msg);
			pM->m_nRecv++;
			pM->m_tIntSec = (static_cast<float>(tNow - pM->m_tLastRecv)) * kSecPerNs;
			pM->m_tLastRecv = tNow;
			pM->m_tOutRecv.reStart(tNow);
			return;
		}

		RTCM_MSG message;
		message.init();
		message.m_msgID = msg.m_msgID;
		message.updateTo(msg);
		message.m_nRecv++;
		message.m_tLastRecv = tNow;
		message.m_tOutRecv.reStart(tNow);
		m_vMsg.push_back(message);
	}

	void w_RTCMCast::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			sendMsg();
		}
	}

	void w_RTCMCast::updateR(void)
	{
		RTCM_MSG rtcmMsg;
		rtcmMsg.init();

		while (m_pTr->bRun())
		{
			if (readMsg(&rtcmMsg))
			{
				handleMsg(rtcmMsg);
				m_pT->run();
				rtcmMsg.init();
				m_nCMDrecv++;

				continue;
			}

			m_pTr->autoFPS();
		}
	}

}
