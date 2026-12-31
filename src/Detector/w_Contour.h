/*
 * w_Contour.h
 *
 *  Created on: Jan 18, 2019
 *      Author: yankai
 */

#ifndef OPENKAI_DETECTOR_W_CONTOUR_H
#define OPENKAI_DETECTOR_W_CONTOUR_H

#include "w_DetectorBase.h"

namespace kai
{

	class w_Contour : public w_DetectorBase
	{
	public:
		w_Contour();
		virtual ~w_Contour();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual bool check(void);

	private:
		void detect(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_Contour *)pInstance)->update();
			return NULL;
		}

	protected:
		int m_mode = RETR_EXTERNAL;
		int m_method = CHAIN_APPROX_NONE;
	};

}
#endif
