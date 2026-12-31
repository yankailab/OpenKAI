/*
 * _webSocket.h
 *
 *  Created on: August 8, 2016
 *      Author: yankai
 */

#ifndef OPENKAI_IO_W_WEB_SOCKET_H
#define OPENKAI_IO_W_WEB_SOCKET_H

#include "w_IOBase.h"

namespace kai
{
	class w_WebSocket : public w_IOBase
	{
	public:
		w_WebSocket();
		virtual ~w_WebSocket() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		virtual void console(void *pConsole) override;

		d_BytePacketStream *getBytePacketStreamIn(void);
		d_BytePacketStream *getBytePacketStreamOut(void);

	protected:
		// Accepted clients own streams when no named DataObjects are configured.
		d_BytePacketStream m_bpStreamIn;
		d_BytePacketStream m_bpStreamOut;

	};

}
#endif
