/*
 * w_OCVWindow.h
 *
 *  Created on: Dec 7, 2016
 *      Author: Kai Yan
 */

#ifndef OPENKAI_UI_W_OCV_WINDOW_H
#define OPENKAI_UI_W_OCV_WINDOW_H

#include "../DataObject/d_RGBFrame.h"
#include "../DataObject/d_BBoxStream.h"

#include "../Base/w_ModuleBase.h"

#include "../Base/cv.h"
#include <opencv2/highgui.hpp>

namespace kai
{
	class w_OCVWindow : public w_ModuleBase
	{
	public:
		w_OCVWindow();
		virtual ~w_OCVWindow();

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

	protected:
		void updateWindow(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_OCVWindow *)pInstance)->update();
			return NULL;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		d_BBoxStream *m_pBBoxin = nullptr;

		Vector2i m_vSize = Vector2i(1280, 720);
		bool m_bFullScreen = false;

		string m_gstOutput = "";
		VideoWriter m_gst;
	};

}
#endif
