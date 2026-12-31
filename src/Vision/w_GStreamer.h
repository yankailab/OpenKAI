// w_GStreamer.h
// Created on: Dec 21, 2017
// Author: yankai

#ifndef OPENKAI_VISION_W_G_STREAMER_H
#define OPENKAI_VISION_W_G_STREAMER_H

#include "w_RGBBase.h"

#include <string>

namespace kai
{

	class w_GStreamer : public w_RGBBase
	{
	public:
		w_GStreamer();
		virtual ~w_GStreamer() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		bool open(void) override;
		void close(void) override;

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_GStreamer *>(pInstance))->update();
			return nullptr;
		}

	protected:
		string m_pipeline = "";
		VideoCapture m_gst;
		int m_nInitRead = 1;
	};

}
#endif
