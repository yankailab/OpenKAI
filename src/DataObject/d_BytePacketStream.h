// d_BytePacketStream.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_BYTE_PACKET_STREAM_H
#define OPENKAI_DATA_OBJECT_D_BYTE_PACKET_STREAM_H

#include "d_DataObjStream.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace kai
{

	struct BYTE_PACKET
	{
		vector<uint8_t> m_vB;
		uint64_t m_tStamp = 0;
		uint64_t m_connectionGeneration = 0; // optional transport session; 0 is unknown

		bool clear(size_t nB = 0)
		{
			m_vB.clear();
			m_tStamp = 0;
			m_connectionGeneration = 0;

			if (nB > 0)
			{
				m_vB.reserve(nB);
			}

			return true;
		}

		void set(const vector<uint8_t> &vB, uint64_t tStamp = 0, uint64_t connectionGeneration = 0)
		{
			m_vB = vB;
			m_connectionGeneration = connectionGeneration;
			updateTstamp(tStamp);
		}

		const vector<uint8_t> &get(void)
		{
			return m_vB;
		}

		void updateTstamp(uint64_t tStamp = 0)
		{
			if (tStamp == 0)
			{
				m_tStamp = getTns();
			}
			else
			{
				m_tStamp = tStamp;
			}
		}

		uint64_t getTstamp(void)
		{
			return m_tStamp;
		}
	};

	class d_BytePacketStream : public d_DataObjStream<BYTE_PACKET>
	{
	public:
		d_BytePacketStream();
		virtual ~d_BytePacketStream() override;
		bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;

		void console(void *pConsole) override;

		bool clear(size_t nPacket = 0, size_t nPacketBuf = 0);

	protected:
		size_t m_nPacket = 256; // maximum retained packets
		size_t m_nPbuf = 2000; // initial byte capacity of each packet
	};

}
#endif
