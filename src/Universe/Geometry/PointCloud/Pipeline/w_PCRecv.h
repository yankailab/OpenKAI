// w_PCRecv.h
// Created on: Oct 8, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_RECV_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_RECV_H

#include "../../../w_TransformRigid.h"
#include "../../../../DataObject/d_PCLFrame.h"
#include "../../../../DataObject/d_BytePacketStream.h"
#include "PCStreamProtocol.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kai
{
	class w_PCRecv : public w_ModuleBase
	{
	public:
		w_PCRecv();
		virtual ~w_PCRecv() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		bool check(void) override;
		virtual void clear(void);

	protected:
		void inputByte(uint8_t byte);
		void decodePacket(void);

	private:
		void update(void) override;

		static void *getUpdate(void *pThis)
		{
			static_cast<w_PCRecv *>(pThis)->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		d_PCLFrame *m_pPCLout = nullptr;
		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		vector<uint8_t> m_vPacket;
		size_t m_nPacketBytes = 0;
		// Private decoder staging; only complete frames enter the DataObject.
		vector<GEOMETRY_POINT> m_vPendingPoints;
		uint64_t m_tPendingStamp = 0;
		uint32_t m_nPendingPoints = 0;
		uint32_t m_nPmax = 2000000;
	};
}
#endif
