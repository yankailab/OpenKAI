// w_VideoFile.h
// Created on: Aug 5, 2018
// Author: yankai

#ifndef OPENKAI_VISION_W_VIDEO_FILE_H
#define OPENKAI_VISION_W_VIDEO_FILE_H

#include "w_RGBBase.h"

#include <string>

namespace kai
{

	class w_VideoFile : public w_RGBBase
	{
	public:
		w_VideoFile();
		virtual ~w_VideoFile() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		void close(void) override;

	private:
		bool open(void) override;
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_VideoFile *>(pInstance))->update();
			return nullptr;
		}

	protected:
		VideoCapture m_vc;
		string m_videoFile = "";
	};

}
#endif
