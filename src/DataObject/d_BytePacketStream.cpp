// d_BytePacketStream.cpp
// Created on: Sep 28, 2026
// Author: yankai

#include "d_BytePacketStream.h"

#include <limits>

namespace kai
{

	d_BytePacketStream::d_BytePacketStream()
	{
		clear();
	}

	d_BytePacketStream::~d_BytePacketStream()
	{
	}

	bool d_BytePacketStream::loadConfig(void)
	{
		IF_F(!this->d_DataObjStream::loadConfig());
		json &config = *m_pJ;

		jKv(config, "nPacket", m_nPacket);
		jKv(config, "nPbuf", m_nPbuf);
		IF_Le_F(m_nPacket <= 0, "Invalid d_BytePacketStream capacity");

		return clear(m_nPacket, m_nPbuf);
	}

	bool d_BytePacketStream::saveConfig(bool bExport)
	{
		IF_F(!this->d_DataObjStream::saveConfig(false));
		{
			std::shared_lock lock(m_sMutex);
			json &config = *m_pJ;
			config["nPacket"] = m_nPacket;
			config["nPbuf"] = m_nPbuf;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void d_BytePacketStream::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjStream::console(pConsole);
	}

	bool d_BytePacketStream::clear(size_t nPacket, size_t nPacketBuf)
	{
		std::unique_lock lock(m_sMutex);

		IF_F((nPacket > std::numeric_limits<int>::max()) ||
		     (nPacketBuf > std::numeric_limits<int>::max()));

		if (nPacket > 0)
		{
			m_nPacket = nPacket;
		}

		if (nPacketBuf > 0)
		{
			m_nPbuf = nPacketBuf;
		}

		IF_F(m_nPacket <= 0);

		m_vElement.resize(m_nPacket);
		for (BYTE_PACKET &bp : m_vElement)
		{
			bp.clear(m_nPbuf);
		}

		m_iBset = 0;
		// Keep the timestamp watermark so existing readers survive a clear.
		updateTstamp();

		return true;
	}

}
