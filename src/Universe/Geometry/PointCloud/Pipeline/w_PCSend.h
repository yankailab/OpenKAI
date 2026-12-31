// w_PCSend.h
// Created on: Oct 8, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_SEND_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_SEND_H

#include "../../../w_TransformRigid.h"
#include "../../../../DataObject/d_PCLFrame.h"
#include "../../../../DataObject/d_BytePacketStream.h"
#include "PCStreamProtocol.h"

#include <cstdint>
#include <vector>

namespace kai
{
	class w_PCSend : public w_ModuleBase
	{
	public:
		w_PCSend();
		virtual ~w_PCSend() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		bool check(void) override;

	private:
		void sendPC(void);
		void update(void) override;

		static void *getUpdate(void *pThis)
		{
			static_cast<w_PCSend *>(pThis)->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		d_BytePacketStream *m_pBpStreamout = nullptr;
		d_PCLFrame *m_pPCLin = nullptr;
		uint64_t m_tInput = 0;
		vector<GEOMETRY_POINT> m_vPoints;
		vector<uint8_t> m_vPacket;
		int m_nB = 2000;
		uint64_t m_tInt = kNsPerSec / 10;
	};
}
#endif
