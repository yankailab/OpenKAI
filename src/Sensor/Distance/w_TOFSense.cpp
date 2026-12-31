// Created on: July 15, 2020
// Author: yankai
#include "w_TOFSense.h"
#include "DistancePoint.h"
#include "../../UI/w_Console.h"

namespace kai
{

	w_TOFSense::w_TOFSense()
	{
	}

	w_TOFSense::~w_TOFSense()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		DEL_ARRAY(m_frame.m_pB);
	}

	bool w_TOFSense::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv<float>(config, "vRange", m_vRange);
		IF_F(!m_vRange.allFinite() || m_vRange.x() < 0 || m_vRange.x() >= m_vRange.y());

		jKv(config, "nDiv", m_nDiv);
		IF_F(m_nDiv <= 0 || m_nDiv > 256);
		jKv(config, "fovH", m_fovH);
		IF_F(!std::isfinite(m_fovH) || m_fovH <= 0 || m_fovH > 360);
		m_vPoints.assign(m_nDiv, GEOMETRY_POINT());

		m_frame.init(16);

		return true;
	}

	bool w_TOFSense::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		json &config = *m_pJ;
		config["vRange"] = {m_vRange.x(), m_vRange.y()};
		config["nDiv"] = m_nDiv;
		config["fovH"] = m_fovH;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_TOFSense::link(InstanceMgr *pM)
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

	bool w_TOFSense::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_TOFSense::console(void *pConsole)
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

	int32_t w_TOFSense::int24Value(uint8_t *pD)
	{
		OPENKAI_RETURN_IF_NULL(pD, -1);

		int32_t value = pD[0] | (pD[1] << 8) | (pD[2] << 16);
		if (value & 0x800000)
		{
			value -= 0x1000000;
		}
		return value;
	}

	uint8_t w_TOFSense::verifyCheckSum(const uint8_t *data, size_t dataLength)
	{
		uint8_t sum = 0;
		for (size_t i = 0; i < dataLength - 1; i++)
		{
			sum += data[i];
		}
		return sum == data[dataLength - 1];
	}

	bool w_TOFSense::readByte(uint8_t *pB)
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

	bool w_TOFSense::readCMD(void)
	{
		uint8_t byte;

		while (readByte(&byte))
		{
			if (m_frame.m_header != 0)
			{
				m_frame.m_pB[m_frame.m_iB] = byte;
				m_frame.m_iB++;

				if (m_frame.m_iB == 2)
				{
					// m_frame.m_nPayload = ;
				}
				else
				{
					OPENKAI_RETURN_IF(m_frame.m_iB >= 16, true);
				}
			}
			else if (byte == kNLINKBegin)
			{
				m_frame.m_header = byte;
				m_frame.m_pB[0] = byte;
				m_frame.m_iB = 1;
			}
		}

		return false;
	}

	void w_TOFSense::handleCMD(void)
	{
		const uint8_t cs = verifyCheckSum(m_frame.m_pB, 16);
		TOFSENSE_SENSOR rf;
		memcpy(&rf, m_frame.m_pB, 16);
		m_frame.reset();
		IF_(!cs);

		IF_(!m_pPCLout || rf.m_id >= m_vPoints.size());

		const uint64_t tStamp = getTns();
		float distanceM = int24Value(reinterpret_cast<uint8_t *>(&rf.m_distance)) * 0.001f;
		if (rf.m_distanceStatus != 0)
		{
			distanceM = -1;
		}
		m_vPoints[rf.m_id] = distancePoint(distanceM, rf.m_signalStrength, rf.m_id, m_nDiv,
			m_fovH, m_vRange, tStamp);
		m_pPCLout->set(m_vPoints, tStamp);
	}

	void w_TOFSense::update(void)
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
