// w_BenewakeTF.h
// Created on: July 24, 2021
// Author: yankai

#ifndef OPENKAI_SENSOR_DISTANCE_W_BENEWAKE_TF_H
#define OPENKAI_SENSOR_DISTANCE_W_BENEWAKE_TF_H

#include "../../Base/w_ModuleBase.h"
#include "../../DataObject/d_PCLFrame.h"
#include "../../DataObject/d_BytePacketStream.h"
#include "../../Base/macro.h"

#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <vector>

constexpr int kBenewakeBegin = 0x59;

namespace kai
{

	struct BENEWAKE_FRAME
	{
		void init(int nB)
		{
			DEL_ARRAY(m_pB);
			reset();

			if (nB <= 0)
			{
				nB = 256;
			}
			m_pB = new uint8_t[nB];
		}

		void reset(void)
		{
			m_header = 0;
			m_iB = 0;
		}

		uint8_t m_header;
		int m_iB;
		uint8_t *m_pB = nullptr;
	};

	class w_BenewakeTF : public w_ModuleBase
	{
	public:
		w_BenewakeTF();
		~w_BenewakeTF() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;

		uint8_t verifyCheckSum(const uint8_t *data, size_t dataLength);

	private:
		bool readByte(uint8_t *pB);
		bool readCMD(void);
		void handleCMD(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_BenewakeTF *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_PCLFrame *m_pPCLout = nullptr;
		Vector2f m_vRange = Vector2f(0, FLT_MAX);

		d_BytePacketStream *m_pBpStreamin = nullptr;
		uint64_t m_tLastBpStreamIn = 0;
		vector<uint8_t> m_vBytesIn;
		size_t m_iByteIn = 0;
		BENEWAKE_FRAME m_frame;
	};

}
#endif
