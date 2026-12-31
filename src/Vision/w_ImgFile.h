// w_ImgFile.h
// Created on: Aug 5, 2018
// Author: yankai

#ifndef OPENKAI_VISION_W_IMG_FILE_H
#define OPENKAI_VISION_W_IMG_FILE_H

#include "w_RGBBase.h"

#include <string>

namespace kai
{

	class w_ImgFile : public w_RGBBase
	{
	public:
		w_ImgFile();
		virtual ~w_ImgFile() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;

	private:
		bool open(void) override;
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_ImgFile *>(pInstance))->update();
			return nullptr;
		}

	protected:
		string m_file = "";
	};

}
#endif
