// w_DetectorBase.h
// Created on: Aug 17, 2016
// Author: yankai

#ifndef OPENKAI_DETECTOR_W_DETECTOR_BASE_H
#define OPENKAI_DETECTOR_W_DETECTOR_BASE_H

#include "../DataObject/d_RGBFrame.h"
#include "../DataObject/d_BBoxStream.h"

#include "../Base/w_ModuleBase.h"
#include "../Utility/utilCV.h"

#include <cstdint>
#include <string>
#include <vector>

namespace kai
{

	class w_DetectorBase : public w_ModuleBase
	{
	public:
		w_DetectorBase();
		virtual ~w_DetectorBase() override;

		virtual bool loadConfig(void) override;
		virtual bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

		virtual bool loadModel(void);
		virtual int getClassIdx(string &className);
		virtual string getClassName(int iClass);

	protected:
		// input/output DataObjects
		d_RGBFrame *m_pRGBin = nullptr;
		d_BBoxStream *m_pBBout = nullptr;
		uint64_t m_tLastInput = 0;

		// model
		string m_fModel = "";
		string m_fWeight = "";
		string m_fMean = "";
		string m_fClass = "";
		vector<string> m_vClass;
	};

}
#endif
