/*
 * w_Rotate.h
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_ROTATE_H
#define OPENKAI_VISION_PIPELINE_W_ROTATE_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Rotate : public w_RGBBase
	{
	public:
		w_Rotate();
		virtual ~w_Rotate() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Rotate *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		int m_code = 0;
	};

}
#endif
