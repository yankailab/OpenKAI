#include "w_USRCANET.h"
#include "../UI/w_Console.h"

namespace kai
{

	w_USRCANET::w_USRCANET()
	{
	}

	w_USRCANET::~w_USRCANET()
	{
		stop();
		DEL(m_pTr);
	}

	bool w_USRCANET::loadConfig(void)
	{
		stop();
		IF_F(!w_ModuleBase::loadConfig());
		json &j = *m_pJ;

		if (!j.contains("threadR"))
		{
			j["threadR"] = {{"fps", m_pT->getTargetFPS()}};
		}

		DEL(m_pTr);
		m_pTr = createThread(jK(j, "threadR"), "threadR");
		return m_pTr != nullptr;
	}

	bool w_USRCANET::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		IF_F(m_pTr && !m_pTr->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_USRCANET::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n;
		jKv(j, "d_BytePacketStreamIn", n);
		m_pBpStreamin =
		    dynamic_cast<d_BytePacketStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pBpStreamin, "d_BytePacketStreamIn not found: " + n);

		n.clear();
		jKv(j, "d_BytePacketStreamOut", n);
		m_pBpStreamout =
		    dynamic_cast<d_BytePacketStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pBpStreamout, "d_BytePacketStreamOut not found: " + n);

		n.clear();
		jKv(j, "d_CANFrameStreamIn", n);
		m_pCANFramein =
		    dynamic_cast<d_CANFrameStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pCANFramein, "d_CANFrameStreamIn not found: " + n);

		n.clear();
		jKv(j, "d_CANFrameStreamOut", n);
		m_pCANFrameout =
		    dynamic_cast<d_CANFrameStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pCANFrameout, "d_CANFrameStreamOut not found: " + n);
		IF_Le_F((m_pCANFramein != nullptr) != (m_pBpStreamout != nullptr),
		        "d_CANFrameStreamIn and d_BytePacketStreamOut must be configured together");
		IF_Le_F((m_pBpStreamin != nullptr) != (m_pCANFrameout != nullptr),
		        "d_BytePacketStreamIn and d_CANFrameStreamOut must be configured together");
		IF_Le_F(!bOpen(), "No CAN frame streams configured");

		m_tLastCANFrameIn = 0;
		m_tLastBpStreamIn = 0;
		m_vFrameBytes.clear();
		m_readConnectionGeneration = 0;
		return true;
	}

	bool w_USRCANET::start(void)
	{
		IF_F(!check() || !bStopped());
		if (!m_pT->startThread(getUpdateW, this) ||
			!m_pTr->startThread(getUpdateR, this))
		{
			stop();
			return false;
		}
		return true;
	}

	bool w_USRCANET::check(void)
	{
		IF_F(!m_pTr || !bOpen());
		return w_ModuleBase::check();
	}

	void w_USRCANET::console(void *pConsole)
	{
		NULL_(pConsole);
		w_ModuleBase::console(pConsole);
		if (m_pTr)
		{
			m_pTr->console(pConsole);
		}

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("bOpen = " + i2str(bOpen()), 1);
		pC->addMsg("nFrameRecv = " + i2str(m_nFrameRecv.load()), 1);
	}

	bool w_USRCANET::bRun(void)
	{
		return (m_pT && m_pT->bRun()) || (m_pTr && m_pTr->bRun());
	}

	bool w_USRCANET::bRunning(void)
	{
		return (m_pT && m_pT->bRunning()) || (m_pTr && m_pTr->bRunning());
	}

	bool w_USRCANET::bStopped(void)
	{
		return (!m_pT || m_pT->bStopped()) && (!m_pTr || m_pTr->bStopped());
	}

	void w_USRCANET::pause(void)
	{
		if (m_pT)
		{
			m_pT->pause();
		}
		if (m_pTr)
		{
			m_pTr->pause();
		}
	}

	void w_USRCANET::resume(void)
	{
		if (m_pT)
		{
			m_pT->run();
		}
		if (m_pTr)
		{
			m_pTr->run();
		}
	}

	void w_USRCANET::stop(void)
	{
		// Wake both workers before waiting for either to finish.
		if (m_pT)
		{
			m_pT->stop();
		}
		if (m_pTr)
		{
			m_pTr->stop();
		}
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pTr)
		{
			m_pTr->join();
		}
	}

	bool w_USRCANET::open(void)
	{
		return bOpen();
	}

	bool w_USRCANET::bOpen(void)
	{
		return ((m_pCANFramein != nullptr) == (m_pBpStreamout != nullptr)) &&
		       ((m_pBpStreamin != nullptr) == (m_pCANFrameout != nullptr)) &&
		       (m_pCANFramein || m_pCANFrameout);
	}

	void w_USRCANET::close(void)
	{
		// The linked byte streams own the transport connection.
	}

	bool w_USRCANET::sendFrame(void)
	{
		IF_F(!check() || !m_pCANFramein || !m_pBpStreamout);

		vector<CAN_FRAME> vFrames;
		m_pCANFramein->get(vFrames, m_tLastCANFrameIn);
		bool bSent = false;
		for (const CAN_FRAME &f : vFrames)
		{
			// The stream timestamp can be newer than its individual frames.
			m_tLastCANFrameIn = std::max(m_tLastCANFrameIn, f.m_tStamp);
			IF_CONT(f.m_nData > 8 || f.m_id > (f.m_bExtended ? 0x1FFFFFFFU : 0x7FFU));

			vector<uint8_t> vBytes(kCANETBufferSize, 0);
			vBytes[0] = f.m_nData;
			if (f.m_bExtended)
			{
				vBytes[0] |= (1 << 7);
			}
			if (f.m_bRTR)
			{
				vBytes[0] |= (1 << 6);
			}

			// USR CANET identifiers use network (big-endian) byte order.
			vBytes[1] = (f.m_id >> 24) & 0xFF;
			vBytes[2] = (f.m_id >> 16) & 0xFF;
			vBytes[3] = (f.m_id >> 8) & 0xFF;
			vBytes[4] = f.m_id & 0xFF;
			memcpy(&vBytes[5], f.m_pData, f.m_nData);
			m_pBpStreamout->add({{vBytes, getTns()}});
			bSent = true;

			LOG_I("Sent: id=" + i2str(f.m_id) + ", len=" + i2str(f.m_nData));
		}
		return bSent;
	}

	bool w_USRCANET::readFrame(void)
	{
		IF_F(!check() || !m_pBpStreamin || !m_pCANFrameout);

		vector<BYTE_PACKET> vPackets;
		m_pBpStreamin->get(vPackets, m_tLastBpStreamIn);
		vector<CAN_FRAME> vFrames;
		for (const BYTE_PACKET &packet : vPackets)
		{
			if (packet.m_connectionGeneration != m_readConnectionGeneration)
			{
				// A new connection starts at a record boundary, not the old partial record.
				m_vFrameBytes.clear();
				m_readConnectionGeneration = packet.m_connectionGeneration;
			}
			m_vFrameBytes.insert(m_vFrameBytes.end(), packet.m_vB.begin(), packet.m_vB.end());
			m_tLastBpStreamIn = std::max(m_tLastBpStreamIn, packet.m_tStamp);

			// Decode before the next packet can introduce a connection boundary.
			size_t nConsumed = 0;
			while (m_vFrameBytes.size() - nConsumed >= kCANETBufferSize)
			{
				const uint8_t *pB = m_vFrameBytes.data() + nConsumed;
				nConsumed += kCANETBufferSize;

				CAN_FRAME f;
				f.m_bExtended = (pB[0] & (1 << 7)) != 0;
				f.m_bRTR = (pB[0] & (1 << 6)) != 0;
				f.m_nData = pB[0] & 0x0F;
				f.m_id = (static_cast<uint32_t>(pB[1]) << 24) |
				         (static_cast<uint32_t>(pB[2]) << 16) |
				         (static_cast<uint32_t>(pB[3]) << 8) | static_cast<uint32_t>(pB[4]);
				// Every record occupies 13 bytes, even if its control byte is invalid.
				IF_CONT((pB[0] & 0x30) || f.m_nData > 8 ||
				        f.m_id > (f.m_bExtended ? 0x1FFFFFFFU : 0x7FFU));

				memcpy(f.m_pData, &pB[5], f.m_nData);
				m_tLastCANFrameOut = std::max(getTns(), m_tLastCANFrameOut + 1);
				f.m_tStamp = m_tLastCANFrameOut;
				vFrames.push_back(f);

				LOG_I("Recv: id=" + i2str(f.m_id) + ", len=" + i2str(f.m_nData));
			}

			if (nConsumed > 0)
			{
				m_vFrameBytes.erase(m_vFrameBytes.begin(), m_vFrameBytes.begin() + nConsumed);
			}
		}
		IF_F(vFrames.empty());
		m_pCANFrameout->add(vFrames, m_tLastCANFrameOut);
		m_nFrameRecv += vFrames.size();
		return true;
	}

	w_Thread *w_USRCANET::getThread(const string &name)
	{
		if (m_pTr && m_pTr->getName() == name)
		{
			return m_pTr;
		}
		return w_ModuleBase::getThread(name);
	}

	void w_USRCANET::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}
			sendFrame();
		}
	}

	void w_USRCANET::updateR(void)
	{
		while (m_pTr->bRun())
		{
			m_pTr->autoFPS();
			if (!m_pTr->bRun())
			{
				break;
			}
			readFrame();
		}
	}

}
