/*
 * _OCVwindow.h
 *
 *  Created on: Dec 7, 2016
 *      Author: Kai Yan
 */

#ifndef OpenKAI_src_UI_OCVwindow_H_
#define OpenKAI_src_UI_OCVwindow_H_

#include "../DataObject/d_RGBFrame.h"
#include "../DataObject/d_BBoxStream.h"

#include "../Base/w_ModuleBase.h"

#include "../Base/cv.h"
#include <opencv2/highgui.hpp>

namespace kai
{
	class _OCVwindow : public w_ModuleBase
	{
	public:
		_OCVwindow();
		virtual ~_OCVwindow();

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);

	protected:
		void updateWindow(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_OCVwindow *)This)->update();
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
