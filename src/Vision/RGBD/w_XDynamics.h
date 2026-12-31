// w_XDynamics.h
// Created on: Jan 2, 2024
// Author: yankai

#ifndef OPENKAI_VISION_RGBD_W_X_DYNAMICS_H
#define OPENKAI_VISION_RGBD_W_X_DYNAMICS_H

#include "w_RGBDBase.h"
#include "../../Base/macro.h"

#include <xdyn_strm/xdyn_streamer.h>
#include <xdyn_strm/xdyn_define.h>
#include <xdyn_strm/xdyn_utils.h>
#include <xdyn_rgbd/sialib_TofRGBProc.h>
#include <xdyn_rgbd/siaGlobalOuter_RGBProc.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>

namespace kai
{
	using namespace XD;
}

namespace kai
{
	struct XDCtrl
	{
		Vector4i m_vPhaseInt = {1000000, 1000000, 0, 0};
		Vector4i m_vSpaceInt = {1000000, 1000000, 0, 0};
		Vector2i m_vFreq = {62, 25};

		int m_binning = XDYN_BINNING_MODE_2x2;
		int m_phaseMode = XDYN_PHASE_MODE_1;
		int m_mirrorMode = XDYN_MIRROR_MODE_NONE;
		int m_algMode = XDYN_ALG_MODE_EMB_ALG_IPC_PASS;

		int m_rgbStride = 0;
		int m_rgbFmt = 4;

		uint8_t m_bAE = 1;
		uint16_t m_preDist = 4000;

		uint8_t m_dTdnMethod = 0;
		uint8_t m_dTdnLev = 0;
		uint8_t m_dSdnMethod = 0;
		uint8_t m_dSdnLev = 0;

		uint8_t m_gTdnMethod = 0;
		uint8_t m_gTdnLev = 0;
		uint8_t m_gSdnMethod = 0;
		uint8_t m_gSdnLev = 0;

		uint8_t m_dFlyPixLev = 0;
	};

	struct XDHandle
	{
		void init(void)
		{
			m_bInit = false;
			m_pHDL = nullptr;
			memset(&m_rp, 0, sizeof(CALIPARAS_RP));
			memset(&m_dyn, 0, sizeof(RP_DYNPARA));
			memset(&m_in, 0, sizeof(RP_INPARAS));
			memset(&m_out, 0, sizeof(RP_OUTPARAS));
		}

		void release(void)
		{
			IF_(!m_bInit);
			NULL_(m_pHDL);

			sitrpRelease(&m_pHDL, FALSE);
			m_pHDL = nullptr;
			m_bInit = false;

			if (m_out.pstrRGBD)
			{
				free(m_out.pstrRGBD);
			}
		}

		bool m_bInit;
		void *m_pHDL;

		CALIPARAS_RP m_rp;
		RP_DYNPARA m_dyn;
		RP_INPARAS m_in;
		RP_OUTPARAS m_out;
	};

	class w_XDynamics : public w_RGBDBase
	{
	public:
		w_XDynamics();
		virtual ~w_XDynamics() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual bool start(void) override;
		void stop(void) override;
		virtual void console(void *pConsole) override;

		virtual bool open(void) override;
		virtual void close(void) override;

		static void sCbEvent(void *pHandle, int event, void *pData)
		{
			w_XDynamics *pXD = static_cast<w_XDynamics *>(pHandle);

			if (event == XDYN_CB_EVENT_DEVICE_DISCONNECT)
			{
				LOG(INFO) << pXD->getName() << ": " << "Device disconnected";
				pXD->close();
			}
		}

		static void sCbStream(void *pHandle, MemSinkCfg *pCfg, XdynFrame_t *pData)
		{
			NULL_(pHandle);
			w_XDynamics *pXD = static_cast<w_XDynamics *>(pHandle);
			pXD->cbStream(pCfg, pData);
		}

	protected:
		void cbStream(MemSinkCfg *pCfg, XdynFrame_t *pData);
		void runHDL(
			unsigned short *pD,
			unsigned char *pRGB,
			unsigned char *pC);
		bool initHDL(XdynRegParams_t *pRegParams, uint16_t tofW, uint16_t tofH, uint16_t rgbW,
		             uint16_t rgbH);
		void releaseHDL(void);

		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_XDynamics *>(pInstance))->update();
			return nullptr;
		}

	protected:
		int m_xdDevType = XDYN_DEV_TYPE_TOF_RGB;
		int m_xdProductType = XDYN_PRODUCT_TYPE_XD_400;
		XdynCamInfo_t m_xdCamInfo;
		XDYN_Streamer *m_pXDStream = nullptr;
		XDCtrl m_xdCtrl;
		XDHandle m_xdHDL;
	};

}
#endif
