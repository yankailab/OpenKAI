#ifndef OPENKAI_PROTOCOL_W_PWMIO_H
#define OPENKAI_PROTOCOL_W_PWMIO_H

#include "w_ProtocolBase.h"
#include "../Utility/RC.h"

constexpr int kArduCmdPWM = 0;
constexpr int kArduCmdHB = 1;

constexpr int kPWMIOChannels = 16;

namespace kai
{

	class w_PWMIO : public w_ProtocolBase
	{
	public:
		w_PWMIO();
		~w_PWMIO();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual void console(void *pConsole);

		virtual void set(int iChan, uint16_t v);
		virtual uint16_t getRaw(int iChan);

	protected:
		virtual void send(void);
		virtual void handleCMD(const PROTOCOL_CMD &cmd);

	private:
		void updateW(void);
		static void *getUpdateW(void *pInstance)
		{
			((w_PWMIO *)pInstance)->updateW();
			return NULL;
		}

		void updateR(void);
		static void *getUpdateR(void *pInstance)
		{
			((w_PWMIO *)pInstance)->updateR();
			return NULL;
		}

	protected:
		uint8_t m_nCr = 8;
		RC_CHANNEL m_pCr[kPWMIOChannels];

		uint8_t m_nCw = 8;
		RC_CHANNEL m_pCw[kPWMIOChannels];
	};

}
#endif
