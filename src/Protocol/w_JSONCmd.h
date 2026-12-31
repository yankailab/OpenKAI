// w_JSONCmd.h
// Created on: May 6, 2026
// Author: yankai

#ifndef OPENKAI_PROTOCOL_W_JSON_CMD_H
#define OPENKAI_PROTOCOL_W_JSON_CMD_H

#include "w_JSONBase.h"

#include <string>
#include <vector>

namespace kai
{

	class w_JSONCmd : public w_JSONBase
	{
	public:
		w_JSONCmd();
		virtual ~w_JSONCmd() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void stop(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	protected:
		void handleJson(const string &str) override;

	private:
		// main thread
		void send(void) override;
		void sendHeartbeat(void) override;
		void sendConfig(void);
		void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_JSONCmd *>(pInstance))->update();
			return nullptr;
		}

		// UI handler
		void updateR(void);

		static void *getUpdateR(void *pInstance)
		{
			(static_cast<w_JSONCmd *>(pInstance))->updateR();
			return nullptr;
		}

		Base *findModule(const string &name);

	protected:
		vector<Base *> m_vpB;
	};

}
#endif
