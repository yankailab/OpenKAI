/*
 * w_Contrast.h
 *
 *  Created on: March 12, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_CONTRAST_H
#define OPENKAI_VISION_PIPELINE_W_CONTRAST_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Contrast : public w_RGBBase
	{
	public:
		w_Contrast();
		virtual ~w_Contrast() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Contrast *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		double m_alpha = 1.0;
		double m_beta = 0.0;
	};

}
#endif
