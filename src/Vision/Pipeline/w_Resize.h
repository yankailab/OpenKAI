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
		virtual ~w_Resize();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);

	private:
		void filter(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_Resize *)pInstance)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
	};

}
#endif
