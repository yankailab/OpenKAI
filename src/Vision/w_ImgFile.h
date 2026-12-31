/*
 * w_ImgFile.h
 *
 *  Created on: Aug 5, 2018
 *      Author: yankai
 */

#ifndef OPENKAI_VISION_W_IMG_FILE_H
#define OPENKAI_VISION_W_IMG_FILE_H

#include "w_RGBBase.h"

namespace kai
{

	class w_ImgFile : public w_RGBBase
	{
	public:
		w_ImgFile();
		virtual ~w_ImgFile();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);

	private:
		bool open(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_ImgFile *)pInstance)->update();
			return NULL;
		}

	protected:
		string m_file = "";
	};

}
#endif
