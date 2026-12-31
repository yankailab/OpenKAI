/*
 * w_Mask.h
 *
 *  Created on: July 2, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_MASK_H
#define OPENKAI_VISION_PIPELINE_W_MASK_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Mask : public w_RGBBase
	{
	public:
		w_Mask();
		virtual ~w_Mask() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Mask *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		d_RGBFrame *m_pMaskin = nullptr;

	};

}
#endif
