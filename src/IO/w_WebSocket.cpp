/*
 * w_WebSocket.cpp
 *
 *  Created on: August 8, 2016
 *      Author: yankai
 */

#include "w_WebSocket.h"

namespace kai
{

	w_WebSocket::w_WebSocket()
	{
		m_ioStatus = io_unknown;
	}

	w_WebSocket::~w_WebSocket()
	{
		stop();
		close();
	}

	bool w_WebSocket::loadConfig(void)
	{
		IF_F(!this->w_IOBase::loadConfig());
		IF_F(!m_bpStreamIn.clear(1024, 512));
		IF_F(!m_bpStreamOut.clear(1024, 512));

		return true;
	}

	bool w_WebSocket::saveConfig(bool bExport)
	{
		IF_F(!w_IOBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_WebSocket::link(InstanceMgr *pM)
	{
		IF_F(!w_IOBase::link(pM));
		if (!m_pBpStreamin)
		{
			m_pBpStreamin = &m_bpStreamIn;
		}
		if (!m_pBpStreamout)
		{
			m_pBpStreamout = &m_bpStreamOut;
		}
		return true;
	}

	bool w_WebSocket::start(void)
	{
		// Accepted endpoints are serviced by their server's read and write workers.
		return true;
	}

	d_BytePacketStream *w_WebSocket::getBytePacketStreamIn(void)
	{
		return m_pBpStreamin;
	}

	d_BytePacketStream *w_WebSocket::getBytePacketStreamOut(void)
	{
		return m_pBpStreamout;
	}

	void w_WebSocket::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_IOBase::console(pConsole);
	}

}
