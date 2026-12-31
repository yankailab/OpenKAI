/*
 * w_VideoFile.h
 *
 *  Created on: Aug 5, 2018
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_W_VIDEO_FILE_H
#define OPENKAI_VISION_W_VIDEO_FILE_H

#include "w_RGBBase.h"

namespace kai
{

	class w_VideoFile : public w_RGBBase
	{
	public:
		w_VideoFile();
		virtual ~w_VideoFile();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		void close(void);

	private:
		bool open(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_VideoFile *)pInstance)->update();
			return NULL;
		}

	protected:
		VideoCapture m_vc;
		string m_videoFile = "";
	};

}
#endif
