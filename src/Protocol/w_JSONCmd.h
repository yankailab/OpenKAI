/*
 * w_JSONCmd.h
 *
 *  Created on: May 6, 2026
 *      Author: yankai
 */

#ifndef OPENKAI_PROTOCOL_W_JSON_CMD_H
#define OPENKAI_PROTOCOL_W_JSON_CMD_H

#include "w_JSONBase.h"

namespace kai
{

	class w_JSONCmd : public w_JSONBase
	{
	public:
		w_JSONCmd();
		virtual ~w_JSONCmd();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void stop(void) override;
		virtual bool check(void);
		virtual void console(void *pConsole);

	protected:
		void handleJson(const string &str);

	private:
		// main thread
		void send(void);
		void sendHeartbeat(void);
		void sendConfig(void);
		void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_JSONCmd *)pInstance)->update();
			return NULL;
		}

		// UI handler
		void updateR(void);
		static void *getUpdateR(void *pInstance)
		{
			((w_JSONCmd *)pInstance)->updateR();
			return NULL;
		}

		Base* findModule(const string& n);

	protected:
		vector<Base *> m_vpB;
	};

}
#endif
