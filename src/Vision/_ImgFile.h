/*
 * _ImgFile.h
 *
 *  Created on: Aug 5, 2018
 *      Author: yankai
 */

#ifndef OpenKAI_src_Vision__ImgFile_H_
#define OpenKAI_src_Vision__ImgFile_H_

#include "w_RGBBase.h"

namespace kai
{

	class _ImgFile : public w_RGBBase
	{
	public:
		_ImgFile();
		virtual ~_ImgFile();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);

	private:
		bool open(void);
		virtual void update(void);
		static void *getUpdate(void *This)
		{
			((_ImgFile *)This)->update();
			return NULL;
		}

	protected:
		string m_file = "";
	};

}
#endif
