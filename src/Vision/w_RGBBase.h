// w_RGBBase.h
// Created on: Aug 22, 2015
// Author: yankai

#ifndef OPENKAI_VISION_W_RGB_BASE_H
#define OPENKAI_VISION_W_RGB_BASE_H

#include "../Base/cv.h"

#include "../DataObject/d_RGBFrame.h"

#include "../UI/w_Console.h"
#include "../Protocol/w_JSONBase.h"

#include <string>

namespace kai
{
	class w_RGBBase : public w_ModuleBase
	{
	public:
		w_RGBBase();
		virtual ~w_RGBBase() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;

		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual bool open(void);
		virtual bool bOpened(void);
		virtual void close(void);

	protected:
		// output
		d_RGBFrame *m_pRGBout = nullptr;

		// config
		string m_devURI = "";
		bool m_bRGB = true;
		int m_devFPS = 30; // device native FPS
		Vector2i m_vSizeRGB = Vector2i(1280, 720);

		// state
		bool m_bOpened = false;
	};

}
#endif
