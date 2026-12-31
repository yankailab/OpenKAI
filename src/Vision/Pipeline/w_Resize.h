/*
 * w_Resize.h
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_RESIZE_H
#define OPENKAI_VISION_PIPELINE_W_RESIZE_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Resize : public w_RGBBase
	{
	public:
		w_Resize();
		virtual ~w_Resize() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Resize *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
	};

}
#endif
