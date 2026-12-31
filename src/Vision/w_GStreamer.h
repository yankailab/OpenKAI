/*
 * _Gstreamer.h
 *
 *  Created on: Dec 21, 2017
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_W_G_STREAMER_H
#define OPENKAI_VISION_W_G_STREAMER_H

#include "w_RGBBase.h"

namespace kai
{

	class w_GStreamer : public w_RGBBase
	{
	public:
		w_GStreamer();
		virtual ~w_GStreamer();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		bool open(void);
		void close(void);

	private:
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_GStreamer *)pInstance)->update();
			return NULL;
		}

	protected:
		string m_pipeline = "";
		VideoCapture m_gst;
		int m_nInitRead = 1;
	};

}
#endif
