// w_LeddarVu.h
// Created on: Apr 3, 2017
// Author: yankai

#ifndef OPENKAI_SENSOR_DISTANCE_W_LEDDAR_VU_H
#define OPENKAI_SENSOR_DISTANCE_W_LEDDAR_VU_H

#include <modbus.h>

#include "../../Base/w_ModuleBase.h"
#include "../../DataObject/d_PCLFrame.h"

#include <cfloat>
#include <cstdint>
#include <string>

constexpr int kLEDDARMaxDetections = 16;

namespace kai
{

	class w_LeddarVu : public w_ModuleBase
	{
	public:
		w_LeddarVu();
		~w_LeddarVu() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;

	private:
		bool open(void);
		bool updateLidar(void);
		bool updateLidarFast(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_LeddarVu *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_PCLFrame *m_pPCLout = nullptr;
		Vector2f m_vRange = Vector2f(0, FLT_MAX);
		int m_nDiv = 8;
		float m_fovH = 360;

		modbus_t *m_pMb = nullptr;
		string m_port = "";
		int m_baud = 115200;
		// Current slave address being used (because modbus_send_raw_request()
		// doesn't use the address set
		// by modbus_set_slave()):
		int m_slaveAddr = 1;
		// True to use command 0x41 to fetch data; otherwise, we use the standard Modbus registers:
		bool m_bUse0x41 = false;

		uint16_t m_nDetection = 0;

		// configurations
		uint16_t m_nAccumulationsExpo = 5;
		uint16_t m_nOversamplingsExpo = 1;
		uint16_t m_lightSrcPwr = 100;
		uint16_t m_nPoint = 18;
		uint16_t m_oprMode = 1;
		bool m_bAutoLightSrcPwr = false;
		bool m_bDemergeObj = true;
		bool m_bStaticNoiseRemoval = true;
		bool m_bPrecision = true;
		bool m_bSaturationCompensation = true;
		bool m_bOvershootManagement = true;
	};

}
#endif
