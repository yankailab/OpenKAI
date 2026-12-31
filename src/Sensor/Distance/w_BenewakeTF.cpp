// Created on: July 24, 2021
// Author: yankai
#include "w_BenewakeTF.h"
#include "DistancePoint.h"
#include "../../UI/w_Console.h"

namespace kai
{

	w_BenewakeTF::w_BenewakeTF()
	{
	}

	w_BenewakeTF::~w_BenewakeTF()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		DEL_ARRAY(m_frame.m_pB);
	}

	bool w_BenewakeTF::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv<float>(config, "vRange", m_vRange);
		IF_F(!m_vRange.allFinite() || m_vRange.x() < 0 || m_vRange.x() >= m_vRange.y());

		m_frame.init(9);

		return true;
	}

	bool w_BenewakeTF::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		json &config = *m_pJ;
		config["vRange"] = {m_vRange.x(), m_vRange.y()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_BenewakeTF::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_BytePacketStreamIn", instanceName);
		m_pBpStreamin =
		    dynamic_cast<d_BytePacketStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pBpStreamin, "d_BytePacketStreamIn not found: " + instanceName);

		instanceName.clear();
		jKv(config, "d_PCLFrameOut", instanceName);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + instanceName);

		return true;
	}

	bool w_BenewakeTF::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_BenewakeTF::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		NULL_(m_pPCLout);
		vector<GEOMETRY_POINT> points;
		m_pPCLout->get(points);
		string msg = "nDiv=" + i2str(points.size());
		for (const GEOMETRY_POINT &point : points)
		{
			const float distanceM = point.m_tStamp ? point.m_vP.norm() : -1;
			msg += " | " + f2str(distanceM) + " (" + f2str(point.m_vC.x()) + ")";
		}
		(static_cast<w_Console *>(pConsole))->addMsg(msg + " |");
	}

	uint8_t w_BenewakeTF::verifyCheckSum(const uint8_t *data, size_t dataLength)
	{
		uint8_t sum = 0;
		for (size_t i = 0; i < dataLength - 1; i++)
		{
			sum += data[i];
		}
		return sum == data[dataLength - 1];
	}

	bool w_BenewakeTF::readByte(uint8_t *pB)
	{
		NULL_F(m_pBpStreamin);
		if (m_iByteIn == m_vBytesIn.size())
		{
			vector<BYTE_PACKET> vPacket;
			m_pBpStreamin->get(vPacket, m_tLastBpStreamIn);
			m_vBytesIn.clear();
			m_iByteIn = 0;
			for (const BYTE_PACKET &packet : vPacket)
			{
				m_vBytesIn.insert(m_vBytesIn.end(), packet.m_vB.begin(), packet.m_vB.end());
				m_tLastBpStreamIn = packet.m_tStamp;
			}
		}

		IF_F(m_iByteIn == m_vBytesIn.size());
		*pB = m_vBytesIn[m_iByteIn++];
		return true;
	}

	bool w_BenewakeTF::readCMD(void)
	{
		uint8_t byte;

		while (readByte(&byte))
		{
			if (m_frame.m_header != 0)
			{
				m_frame.m_pB[m_frame.m_iB] = byte;
				m_frame.m_iB++;

				OPENKAI_RETURN_IF(m_frame.m_iB >= 9, true);
			}
			else if (byte == kBenewakeBegin)
			{
				m_frame.m_header = byte;
				m_frame.m_pB[0] = byte;
				m_frame.m_iB = 1;
			}
		}

		return false;
	}

	void w_BenewakeTF::handleCMD(void)
	{
		const bool bValid = m_frame.m_pB[1] == kBenewakeBegin && verifyCheckSum(m_frame.m_pB, 9);
		const uint16_t distanceCm = m_frame.m_pB[2] | (m_frame.m_pB[3] << 8);
		const uint16_t amplitude = m_frame.m_pB[4] | (m_frame.m_pB[5] << 8);
		m_frame.reset();
		IF_(!bValid || !m_pPCLout);

		const uint64_t tStamp = getTns();
		GEOMETRY_POINT point =
		    distancePoint(distanceCm * 0.01f, amplitude, 0, 1, 0, m_vRange, tStamp);
		m_pPCLout->set({point}, tStamp);
	}

	void w_BenewakeTF::update(void)
	{
		while (m_pT->bRun())
		{
			if (!m_pBpStreamin || !m_pPCLout)
			{
				m_pT->sleepT(kNsPerSec);
				continue;
			}

			m_pT->autoFPS();

			while (readCMD())
			{
				handleCMD();
			}
		}
	}

}
