#ifndef OPENKAI_PROTOCOL_W_JSON_BASE_H
#define OPENKAI_PROTOCOL_W_JSON_BASE_H

#include "w_ProtocolBase.h"
#include "../UI/w_Console.h"
#include <openssl/md5.h>

namespace kai
{

	class w_JSONBase : public w_ProtocolBase
	{
	public:
		w_JSONBase();
		~w_JSONBase();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

		virtual bool sendJson(const json &j);

	protected:
		virtual void send(void);
		virtual void sendHeartbeat(void);

		virtual bool recvJson(string *pStr);
		virtual void handleJson(const string &str);
		virtual void md5(const string &str, string *pDigest);
		virtual bool str2JSON(const string &str, json &j);

	private:
		void updateW(void);
		static void *getUpdateW(void *pInstance)
		{
			((w_JSONBase *)pInstance)->updateW();
			return NULL;
		}

		void updateR(void);
		static void *getUpdateR(void *pInstance)
		{
			((w_JSONBase *)pInstance)->updateR();
			return NULL;
		}

	protected:
		string m_msgFinishSend = "";
		string m_msgFinishRecv = "EOJ";

		INTERVAL_EVENT m_ieSendHB;
	};

}
#endif
