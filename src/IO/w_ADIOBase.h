// w_ADIOBase.h
// Created on: Jan 6, 2024
// Author: yankai

#ifndef OPENKAI_IO_W_ADIO_BASE_H
#define OPENKAI_IO_W_ADIO_BASE_H

#include "../Base/w_ModuleBase.h"
#include "../UI/w_Console.h"
#include "../Base/macro.h"

#include <cstdint>
#include <vector>

constexpr int kADIOMaxPort = 128;

namespace kai
{
	enum ADIO_PORT_TYPE
	{
		adio_in = 0,
		adio_inout = 1,
		adio_out = 2
	};

	struct ADIO_PORT
	{
		void clear(void)
		{
			m_bDigital = true;
			m_type = adio_out;
			m_addr = 0;
			m_vW = 0;
			m_vR = 0;
		}

		bool bDigital(void)
		{
			return m_bDigital;
		}

		bool writeA(float value)
		{
			IF_F(m_bDigital);

			m_vW = value;
			return true;
		}

		bool writeD(bool value)
		{
			m_vW = (value) ? 1 : 0;
			return true;
		}

		bool writeD(void)
		{
			return (m_vW > 0.5);
		}

		float readA(void)
		{
			return m_vR;
		}

		bool readD(void)
		{
			return (m_vR > 0.5);
		}

		bool m_bDigital;
		ADIO_PORT_TYPE m_type;
		uint16_t m_addr;
		float m_vW; // value to be written
		float m_vR; // value read
	};

	class w_ADIOBase : public w_ModuleBase
	{
	public:
		w_ADIOBase();
		virtual ~w_ADIOBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual void console(void *pConsole) override;

		virtual bool writeD(int iPort, bool value);
		virtual bool readD(int iPort);
		virtual bool writeA(int iPort, float value);
		virtual float readA(int iPort);

	protected:
		virtual void updateW(void);
		virtual void updateR(void);

	protected:
		int m_nPort;
		vector<ADIO_PORT> m_vPort;
	};

}
#endif
