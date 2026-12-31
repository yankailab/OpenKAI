// w_PCSend.cpp
// Created on: Oct 8, 2020
// Author: yankai

#include "w_PCSend.h"

namespace kai
{
	w_PCSend::w_PCSend()
	{
	}

	w_PCSend::~w_PCSend()
	{
	}

	bool w_PCSend::loadConfig(void)
	{
		IF_F(!w_ModuleBase::loadConfig());
		jKv(*m_pJ, "tInt", m_tInt);
		jKv(*m_pJ, "nB", m_nB);
		IF_Le_F(m_nB < static_cast<int>(pcstream::kHeaderBytes + pcstream::kPointBytes) ||
		            m_nB > static_cast<int>(pcstream::kMaxPacketBytes),
		        "Invalid PCL2 packet size nB");
		m_vPacket.resize(m_nB);
		return true;
	}

	bool w_PCSend::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		(*m_pJ)["tInt"] = m_tInt;
		(*m_pJ)["nB"] = m_nB;
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCSend::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		string name;
		jKv(*m_pJ, "d_BytePacketStreamOut", name);
		m_pBpStreamout = dynamic_cast<d_BytePacketStream *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pBpStreamout, "d_BytePacketStreamOut not found: " + name);

		name.clear();
		jKv(*m_pJ, "d_PCLFrameIn", name);
		m_pPCLin =
		    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pPCLin, "d_PCLFrameIn not found: " + name);
		m_tInput = 0;
		return true;
	}

	bool w_PCSend::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCSend::check(void)
	{
		return m_pBpStreamout && m_pPCLin && !m_vPacket.empty() && w_ModuleBase::check();
	}

	void w_PCSend::sendPC(void)
	{
		if (!check())
		{
			m_tInput = 0;
			return;
		}

		if (m_pPCLin->getTstamp() == m_tInput)
		{
			return;
		}
		const uint64_t stamp = m_pPCLin->get(m_vPoints);
		if (stamp == m_tInput || m_vPoints.size() > UINT32_MAX)
		{
			return;
		}

		const size_t pointsPerPacket =
		    (m_vPacket.size() - pcstream::kHeaderBytes) / pcstream::kPointBytes;
		size_t first = 0;
		do
		{
			const size_t count = std::min(pointsPerPacket, m_vPoints.size() - first);
			const size_t bytes = pcstream::kHeaderBytes + count * pcstream::kPointBytes;
			uint8_t *pBytes = m_vPacket.data();
			std::memcpy(pBytes, pcstream::kMagic, sizeof(pcstream::kMagic));
			pcstream::packUint(pBytes + 4, bytes, 4);
			pcstream::packUint(pBytes + 8, stamp, 8);
			pcstream::packUint(pBytes + 16, m_vPoints.size(), 4);
			pcstream::packUint(pBytes + 20, first, 4);
			for (size_t i = 0; i < count; ++i)
			{
				const GEOMETRY_POINT &point = m_vPoints[first + i];
				uint8_t *pPoint = pBytes + pcstream::kHeaderBytes + i * pcstream::kPointBytes;
				for (int axis = 0; axis < 3; ++axis)
				{
					pcstream::packFloat(pPoint + axis * 4, point.m_vP[axis]);
					pcstream::packFloat(pPoint + 12 + axis * 4, point.m_vC[axis]);
				}
				pcstream::packUint(pPoint + 24, point.m_tStamp, 8);
			}

			m_pBpStreamout->add({{vector<uint8_t>(pBytes, pBytes + bytes), getTns()}});
			first += count;
		}
		while (first < m_vPoints.size() && m_pT->bRun());

		if (first == m_vPoints.size())
		{
			m_tInput = stamp;
		}
		if (m_tInt > 0)
		{
			m_pT->sleepT(m_tInt);
		}
	}

	void w_PCSend::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			sendPC();
		}
	}
}
