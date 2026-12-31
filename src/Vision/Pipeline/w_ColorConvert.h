/*
 * w_ColorConvert.h
 *
 *  Created on: March 12, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_COLOR_CONVERT_H
#define OPENKAI_VISION_PIPELINE_W_COLOR_CONVERT_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_ColorConvert : public w_RGBBase
	{
	public:
		w_ColorConvert();
		virtual ~w_ColorConvert();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);

	private:
		void filter(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_ColorConvert *)pInstance)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		int m_code = COLOR_RGB2GRAY;
	};

}
#endif
