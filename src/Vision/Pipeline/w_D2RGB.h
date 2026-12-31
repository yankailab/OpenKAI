// w_D2RGB.h
// Created on: April 23, 2019
// Author: yankai

#ifndef OPENKAI_VISION_PIPELINE_W_D2_RGB_H
#define OPENKAI_VISION_PIPELINE_W_D2_RGB_H

#include "../RGBD/w_RGBDBase.h"

#include <cstdint>

namespace kai
{

	class w_D2RGB : public w_RGBDBase
	{
	public:
		w_D2RGB();
		virtual ~w_D2RGB() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void draw(void *pMat);

		virtual float depth(const Vector4i &bb);

	private:
		void filter(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_D2RGB *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pDin = nullptr; // calibrated float depth input
		uint64_t m_tLastInput = 0;

		// Histogram limits use this filter's vRangeD configuration.
		int m_nHistLev = 128;
		int m_iHistFrom = 0;
		float m_minHistD = 0.25;
		bool m_bMeasure = true;
	};

}
#endif
