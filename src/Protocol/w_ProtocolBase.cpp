#include "w_ProtocolBase.h"

namespace kai
{

	w_ProtocolBase::w_ProtocolBase()
	{
	}

	w_ProtocolBase::~w_ProtocolBase()
	{
		DEL(m_pTr);
	}

	bool w_ProtocolBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());

		DEL(m_pTr);
		m_pTr = createThread(jK(*m_pJ, "threadR"), "threadR");
		NULL_F(m_pTr);

		return true;
	}

	bool w_ProtocolBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		IF_F(m_pTr && !m_pTr->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ProtocolBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;
		jKv(config, "d_BytePacketStreamIn", instanceName);
		m_pBpStreamin =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pBpStreamin,
		        "d_BytePacketStreamIn not found: " + instanceName);

		instanceName.clear();
		jKv(config, "d_BytePacketStreamOut", instanceName);
		m_pBpStreamout =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pBpStreamout,
		        "d_BytePacketStreamOut not found: " + instanceName);
		IF_F(!m_pBpStreamin && !m_pBpStreamout);

		return true;
	}

	bool w_ProtocolBase::start(void)
	{
		NULL_F(m_pT);
		NULL_F(m_pTr);
		IF_F(!m_pT->startThread(getUpdateW, this));
		return m_pTr->startThread(getUpdateR, this);
	}

	bool w_ProtocolBase::check(void)
	{
		IF_F(!m_pBpStreamin && !m_pBpStreamout);

		return this->w_ModuleBase::check();
	}

	void w_ProtocolBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		if (m_pTr)
		{
			m_pTr->console(pConsole);
		}

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("nCMD = " + i2str(m_nCMDrecv), 1);
	}

	void w_ProtocolBase::send(void)
	{
		IF_(!check());
	}

	bool w_ProtocolBase::readByte(uint8_t *pB)
	{
		NULL_F(m_pBpStreamin);
		NULL_F(pB);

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
			if (m_iByteIn < packet.m_vB.size())
			{
				*pB = packet.m_vB[m_iByteIn++];
				return true;
			}

			m_iPacketIn++;
			m_iByteIn = 0;
		}

		return false;
	}

	bool w_ProtocolBase::readCMD(PROTOCOL_CMD *pCmd)
	{
		IF_F(!check());
		NULL_F(pCmd);

		uint8_t byte;
		while (readByte(&byte))
		{
			if (pCmd->input(byte))
			{
				return true;
			}
		}

		return false;
	}

	void w_ProtocolBase::handleCMD(const PROTOCOL_CMD &cmd)
	{
	}

	void w_ProtocolBase::updateW(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			send();
		}
	}

	void w_ProtocolBase::updateR(void)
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
