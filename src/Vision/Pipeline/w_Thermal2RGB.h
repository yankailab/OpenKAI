/*
 * w_Thermal2RGB.h
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_PIPELINE_W_THERMAL2_RGB_H
#define OPENKAI_VISION_PIPELINE_W_THERMAL2_RGB_H

#include "../w_RGBBase.h"

namespace kai
{

	class w_Thermal2RGB : public w_RGBBase
	{
	public:
		w_Thermal2RGB();
		virtual ~w_Thermal2RGB() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void jsonCmd(const json &j, void *pJSONbase) override;

	private:
		void filter(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Thermal2RGB *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;

		Vector2f m_vTrange = Vector2f::Zero();	// temperature range to show

	};

}
#endif
