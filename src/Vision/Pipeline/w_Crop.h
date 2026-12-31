/*
 * w_Crop.h
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_CROP_H
#define OPENKAI_VISION_PIPELINE_W_CROP_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Crop : public w_RGBBase
	{
	public:
		w_Crop();
		virtual ~w_Crop() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Crop *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		Vector4i m_vRoi = Vector4i::Zero();
	};

}
#endif
