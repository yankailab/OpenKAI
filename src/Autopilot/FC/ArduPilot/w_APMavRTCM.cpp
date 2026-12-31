#include "w_APMavRTCM.h"

namespace kai
{

	w_APMavRTCM::w_APMavRTCM()
	{
	}

	w_APMavRTCM::~w_APMavRTCM()
	{
	}

	bool w_APMavRTCM::loadConfig(void)
	{
		IF_F(!this->w_RTCMCast::loadConfig());

		return true;
	}

	bool w_APMavRTCM::saveConfig(bool bExport)
	{
		IF_F(!w_RTCMCast::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavRTCM::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ProtocolBase::link(
		    pM)); // RTCM input is byte packets; output is queued as MAVLink messages.
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_MavlinkStreamOut", instanceName);
		m_pMavStreamout =
		    dynamic_cast<d_MavlinkStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pMavStreamout);
		NULL_F(m_pBpStreamin);

		return true;
	}

	bool w_APMavRTCM::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);
		IF_F(!m_pT->startThread(getUpdateW, this));
		return m_pTr->startThread(getUpdateR, this);
	}

	bool w_APMavRTCM::check(void)
	{
		NULL_F(m_pMavStreamout);
		NULL_F(m_pBpStreamin);

		return this->w_ProtocolBase::check();
	}

	void w_APMavRTCM::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_RTCMCast::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("iSeq = " + i2str(m_iSeq));
	}

	bool w_APMavRTCM::writeMavlink(RTCM_MSG *pM)
	{
		NULL_F(pM);
		IF_F(!check());
		IF_F(pM->m_nB == 0 || pM->m_nB > sizeof(pM->m_pB));

		const bool bFragmented = pM->m_nB > kGPSDataFragments &&
			pM->m_nB <= 4 * kGPSDataFragments;
		uint8_t iFrag = 0;
		for (size_t iB = 0; iB < pM->m_nB;)
		{
			mavlink_gps_rtcm_data_t message{};
			message.flags = m_iSeq << 3;
			if (bFragmented)
			{
				message.flags |= 1 | (iFrag << 1);
			}
			message.len = std::min<size_t>(kGPSDataFragments, pM->m_nB - iB);
			memcpy(message.data, pM->m_pB + iB, message.len);
			m_pMavStreamout->add<MavGpsRTCMData>(message);
			iB += message.len;
			++iFrag;

			// Payloads over 720 bytes use ordered, unfragmented chunks for the GPS byte stream.
			if (!bFragmented)
			{
				m_iSeq = (m_iSeq + 1) & 0x1F;
			}
		}

		if (bFragmented)
		{
			// A short fragment terminates the sequence unless all four fragments are full.
			if (pM->m_nB % kGPSDataFragments == 0 && iFrag < 4)
			{
				mavlink_gps_rtcm_data_t message{};
				message.flags = (m_iSeq << 3) | (iFrag << 1) | 1;
				m_pMavStreamout->add<MavGpsRTCMData>(message);
			}
			m_iSeq = (m_iSeq + 1) & 0x1F;
		}

		return true;
	}

	void w_APMavRTCM::writeMsg(void)
	{
		IF_(!check());

		// uint64_t tNow = getTns();

		for (size_t i = 0; i < m_vMsg.size(); i++)
		{
			RTCM_MSG *pM = &m_vMsg[i];
			const uint64_t tLr = pM->m_tLastRecv;

			IF_CONT(pM->m_tLastRecv == 0);
			IF_CONT(pM->m_tLastSent == tLr);

			IF_CONT(!writeMavlink(pM));

			pM->m_tLastSent = tLr;
		}
	}

	void w_APMavRTCM::handleMsg(const RTCM_MSG &msg)
	{
		const uint64_t tNow = getTns();

		for (size_t i = 0; i < m_vMsg.size(); i++)
		{
			RTCM_MSG *pM = &m_vMsg[i];
			IF_CONT(pM->m_msgID != msg.m_msgID);

			// IF_(*pM == msg); // TODO: some msg remains same all the time?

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

	void w_APMavRTCM::updateW(void)
	{
		while (m_pT->bRun())
		{
			writeMsg();

			m_pT->sleepT(0);
		}
	}

	void w_APMavRTCM::updateR(void)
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
