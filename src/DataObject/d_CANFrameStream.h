// d_CANFrameStream.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_CAN_FRAME_STREAM_H
#define OPENKAI_DATA_OBJECT_D_CAN_FRAME_STREAM_H

#include "d_DataObjStream.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

constexpr int kCANFrameBufferSize = 64;

namespace kai
{
	struct CAN_FRAME
	{
		void clear(void)
		{
			m_id = 0;
			memset(m_pData, 0, kCANFrameBufferSize);
			m_nData = 0;
			m_bExtended = false;
			m_bRTR = false;
			m_tStamp = 0;
		}

		uint32_t m_id = 0;
		uint8_t m_pData[kCANFrameBufferSize]{};
		uint8_t m_nData = 0;
		bool m_bExtended = false;
		bool m_bRTR = false;
		uint64_t m_tStamp = 0;
	};

	class d_CANFrameStream : public d_DataObjStream<CAN_FRAME>
	{
	public:
		d_CANFrameStream();
		virtual ~d_CANFrameStream() override;
		void console(void *pConsole) override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport = false) override;

		bool clear(size_t nBuf);

	protected:
		uint32_t m_nBuf = 1000;
	};

}
#endif
