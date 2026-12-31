/*
 * w_Invert.h
 *
 *  Created on: March 14, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_INVERT_H
#define OPENKAI_VISION_PIPELINE_W_INVERT_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Invert : public w_RGBBase
	{
	public:
		w_Invert();
		virtual ~w_Invert();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);

	private:
		void filter(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_Invert *)pInstance)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
	};

}
#endif
