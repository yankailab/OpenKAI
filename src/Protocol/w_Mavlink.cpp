#include "w_Mavlink.h"

namespace kai
{
	w_Mavlink::w_Mavlink()
	{
	}

	w_Mavlink::~w_Mavlink()
	{
		stop();
		DEL(m_pTr);
	}

	bool w_Mavlink::loadConfig(void)
	{
		stop();
		IF_F(!this->w_ModuleBase::loadConfig());
		json &config = *m_pJ;

		if (!config.contains("threadR"))
		{
			config["threadR"] = {{"fps", m_pT->getTargetFPS()}};
		}

		DEL(m_pTr);
		m_pTr = createThread(jK(config, "threadR"), "threadR");
		NULL_F(m_pTr);

		jKv(config, "devSysID", m_devSysID);
		jKv(config, "devComID", m_devComID);
		jKv(config, "iMavComm", m_iMavComm);

		m_status = {};
		m_nDroppedPackets = 0;

		return true;
	}

	bool w_Mavlink::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		IF_F(m_pTr && !m_pTr->saveConfig(false));

		json &config = *m_pJ;
		config["devSysID"] = m_devSysID;
		config["devComID"] = m_devComID;
		config["iMavComm"] = m_iMavComm;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Mavlink::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		jKv(config, "d_BytePacketStreamIn", instanceName);
		m_pBpStreamin =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pBpStreamin, "d_BytePacketStreamIn not found: " + instanceName);

		instanceName.clear();
		jKv(config, "d_BytePacketStreamOut", instanceName);
		m_pBpStreamout =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pBpStreamout, "d_BytePacketStreamOut not found: " + instanceName);

		instanceName.clear();
		jKv(config, "d_MavlinkStreamOut", instanceName);
		m_pMavStreamout =
		    dynamic_cast<d_MavlinkStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pMavStreamout, "d_MavlinkStream not found: " + instanceName);

		return true;
	}

	bool w_Mavlink::start(void)
	{
		IF_F(!m_pT || !m_pTr || !bStopped());
		if (!m_pT->startThread(getUpdateW, this) ||
			!m_pTr->startThread(getUpdateR, this))
		{
			stop();
			return false;
		}
		return true;
	}

	bool w_Mavlink::check(void)
	{
		NULL_F(m_pTr);
		IF_F(!m_pMavStreamout);
		IF_F(!m_pBpStreamin);
		IF_F(!m_pBpStreamout);

		return this->w_ModuleBase::check();
	}

	void w_Mavlink::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
		if (m_pTr)
		{
			m_pTr->console(pConsole);
		}
		IF_(!check());

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("d_BytePacketStream linked", 0);
		pC->addMsg("devSysID = " + i2str(m_devSysID) + " devComID = " + i2str(m_devComID));
		pC->addMsg("Dropped packets = " + i2str(m_nDroppedPackets.load()));
	}

	bool w_Mavlink::readMessage(mavlink_message_t *pMsg)
	{
		NULL_F(m_pBpStreamin);
		NULL_F(pMsg);

		if (m_iPacketIn == m_vPacketIn.size())
		{
			m_pBpStreamin->get(m_vPacketIn, m_tLastBpStreamIn);
			m_iPacketIn = 0;
			m_iByteIn = 0;
		}

		while (m_iPacketIn < m_vPacketIn.size())
		{
			const BYTE_PACKET &packet = m_vPacketIn[m_iPacketIn];
			m_tLastBpStreamIn = packet.m_tStamp;

			while (m_iByteIn < packet.m_vB.size())
			{
				const uint8_t result =
				    mavlink_frame_char(m_iMavComm, packet.m_vB[m_iByteIn++], pMsg, &m_status);
				m_nDroppedPackets = m_status.packet_rx_drop_count;
				OPENKAI_RETURN_IF(result == 1, true);

				if (result == 2)
				{
					LOG_I(" -> DROPPED PACKETS:" + i2str(m_status.packet_rx_drop_count));
				}
			}

			m_iPacketIn++;
			m_iByteIn = 0;
		}

		return false;
	}

	void w_Mavlink::updateW(void)
	{
		vector<mavlink_message_t> vMsg;

		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			IF_CONT(!m_pMavStreamout || !m_pBpStreamout);

			const uint64_t tMsgLast = m_pMavStreamout->getEncodedMsgs(vMsg, m_tLastMavStreamIn);
			if (tMsgLast > m_tLastMavStreamIn)
			{
				m_tLastMavStreamIn = tMsgLast;
			}

			uint8_t pB[MAVLINK_MAX_PACKET_LEN];
			for (mavlink_message_t msg : vMsg)
			{
				const int nB = mavlink_msg_to_send_buffer(pB, &msg);
				m_pBpStreamout->add({{vector<uint8_t>(pB, pB + nB), getTns()}});

				LOG_I("Packet added, MSG_ID = " + i2str(static_cast<int>(msg.msgid)) +
				      ", seq = " + i2str(static_cast<int>(msg.seq)));
			}
		}
	}

	void w_Mavlink::updateR(void)
	{
		mavlink_message_t msg;

		while (m_pTr->bRun())
		{
			m_pTr->autoFPS();

			IF_CONT(!m_pMavStreamout);

			IF_CONT(!readMessage(&msg));
			m_pTr->skipSleep();

			// If specified ignore messages from other senders.
			if (m_devSysID > 0)
			{
				IF_CONT(msg.sysid != m_devSysID);
			}

			if (m_devComID > 0)
			{
				IF_CONT(msg.compid != m_devComID);
			}

			m_pMavStreamout->decode(msg);
		}
	}

}
