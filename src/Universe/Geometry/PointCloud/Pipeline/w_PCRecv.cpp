// w_PCRecv.cpp
// Created on: Oct 8, 2020
// Author: yankai

#include "w_PCRecv.h"

namespace kai
{
	w_PCRecv::w_PCRecv()
	{
	}

	w_PCRecv::~w_PCRecv()
	{
	}

	bool w_PCRecv::loadConfig(void)
	{
		IF_F(!w_ModuleBase::loadConfig());
		jKv(*m_pJ, "nPmax", m_nPmax);
		IF_Le_F(m_nPmax == 0, "nPmax must be positive");
		m_vPacket.reserve(pcstream::kMaxPacketBytes);
		return true;
	}

	bool w_PCRecv::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		(*m_pJ)["nPmax"] = m_nPmax;
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCRecv::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		string name;
		jKv(*m_pJ, "d_PCLFrameOut", name);
		m_pPCLout =
		    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + name);

		name.clear();
		jKv(*m_pJ, "d_BytePacketStreamIn", name);
		m_pBpStreamin = dynamic_cast<d_BytePacketStream *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pBpStreamin, "d_BytePacketStreamIn not found: " + name);
		m_tLastBpStreamIn = 0;
		return true;
	}

	bool w_PCRecv::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCRecv::check(void)
	{
		return m_pBpStreamin && m_pPCLout && w_ModuleBase::check();
	}

	void w_PCRecv::clear(void)
	{
		if (m_pPCLout)
		{
			m_pPCLout->set({});
		}
	}

	void w_PCRecv::inputByte(uint8_t byte)
	{
		if (m_vPacket.size() < sizeof(pcstream::kMagic))
		{
			if (byte != pcstream::kMagic[m_vPacket.size()])
			{
				m_vPacket.clear();
				if (byte == pcstream::kMagic[0])
				{
					m_vPacket.push_back(byte);
				}
				return;
			}
		}
		m_vPacket.push_back(byte);
		if (m_vPacket.size() == 8)
		{
			m_nPacketBytes = pcstream::unpackUint(m_vPacket.data() + 4, 4);
			if (m_nPacketBytes < pcstream::kHeaderBytes ||
			    m_nPacketBytes > pcstream::kMaxPacketBytes ||
			    (m_nPacketBytes - pcstream::kHeaderBytes) % pcstream::kPointBytes != 0)
			{
				m_vPacket.clear();
				m_vPendingPoints.clear();
				m_tPendingStamp = 0;
				return;
			}
		}
		if (m_vPacket.size() >= pcstream::kHeaderBytes && m_vPacket.size() == m_nPacketBytes)
		{
			decodePacket();
			m_vPacket.clear();
		}
	}

	void w_PCRecv::decodePacket(void)
	{
		const uint8_t *pBytes = m_vPacket.data();
		const uint64_t stamp = pcstream::unpackUint(pBytes + 8, 8);
		const uint32_t total = pcstream::unpackUint(pBytes + 16, 4);
		const uint32_t first = pcstream::unpackUint(pBytes + 20, 4);
		const size_t count = (m_vPacket.size() - pcstream::kHeaderBytes) / pcstream::kPointBytes;
		if (stamp == 0 || total > m_nPmax || first > total || count > total - first ||
		    (count == 0 && total != 0))
		{
			m_vPendingPoints.clear();
			m_tPendingStamp = 0;
			return;
		}

		if (first == 0)
		{
			m_vPendingPoints.clear();
			m_vPendingPoints.reserve(total);
			m_tPendingStamp = stamp;
			m_nPendingPoints = total;
		}
		if (stamp != m_tPendingStamp ||
			total != m_nPendingPoints || first != m_vPendingPoints.size())
		{
			m_vPendingPoints.clear();
			m_tPendingStamp = 0;
			return;
		}

		const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
		for (size_t i = 0; i < count; ++i)
		{
			const uint8_t *pPoint = pBytes + pcstream::kHeaderBytes + i * pcstream::kPointBytes;
			GEOMETRY_POINT point;
			for (int axis = 0; axis < 3; ++axis)
			{
				point.m_vP[axis] = pcstream::unpackFloat(pPoint + axis * 4);
				point.m_vC[axis] = pcstream::unpackFloat(pPoint + 12 + axis * 4);
			}
			point.m_vP = pose * point.m_vP;
			point.m_tStamp = pcstream::unpackUint(pPoint + 24, 8);
			m_vPendingPoints.push_back(point);
		}
		if (m_vPendingPoints.size() == total)
		{
			m_pPCLout->set(m_vPendingPoints, stamp);
			m_vPendingPoints.clear();
			m_tPendingStamp = 0;
		}
	}

	void w_PCRecv::update(void)
	{
		vector<BYTE_PACKET> vPackets;
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!check())
			{
				m_vPacket.clear();
				m_vPendingPoints.clear();
				m_tPendingStamp = 0;
				continue;
			}

			m_pBpStreamin->get(vPackets, m_tLastBpStreamIn);
			for (const BYTE_PACKET &packet : vPackets)
			{
				for (uint8_t byte : packet.m_vB)
				{
					inputByte(byte);
				}
				m_tLastBpStreamIn = packet.m_tStamp;
			}
		}
	}
}
