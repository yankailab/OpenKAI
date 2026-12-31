/*
 * w_InRange.h
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_IN_RANGE_H
#define OPENKAI_VISION_PIPELINE_W_IN_RANGE_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_InRange : public w_RGBBase
	{
	public:
		w_InRange();
		virtual ~w_InRange();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);

	private:
		void filter(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_InRange *)pInstance)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		Vector3i m_vL = Vector3i::Zero();
		Vector3i m_vH = Vector3i::Zero();
	};

}
#endif
