#ifndef OPENKAI_PROTOCOL_W_PWMIO_H
#define OPENKAI_PROTOCOL_W_PWMIO_H

#include "w_ProtocolBase.h"
#include "../Utility/RC.h"

#define ARDU_CMD_PWM 0
#define ARDU_CMD_HB 1

#define PWMIO_N_CHAN 16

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
		static void *getUpdateW(void *This)
		{
			((w_PWMIO *)This)->updateW();
			return NULL;
		}

		void updateR(void);
		static void *getUpdateR(void *This)
		{
			((w_PWMIO *)This)->updateR();
			return NULL;
		}

	protected:
		uint8_t m_nCr = 8;
		RC_CHANNEL m_pCr[PWMIO_N_CHAN];

		uint8_t m_nCw = 8;
		RC_CHANNEL m_pCw[PWMIO_N_CHAN];
	};

}
#endif
