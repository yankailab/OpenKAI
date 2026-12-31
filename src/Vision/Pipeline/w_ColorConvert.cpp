// w_ColorConvert.cpp
// Created on: March 12, 2019
// Author: yankai

#include "w_ColorConvert.h"

namespace kai
{

	w_ColorConvert::w_ColorConvert()
	{
	}

	w_ColorConvert::~w_ColorConvert()
	{
	}

	bool w_ColorConvert::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "code", m_code);

		return true;
	}

	bool w_ColorConvert::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["code"] = m_code;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ColorConvert::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pRGBin);

		return true;
	}

	bool w_ColorConvert::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_ColorConvert::filter(void)
	{
		Mat mOut;
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		cv::cvtColor(mIn, mOut, m_code);
		m_pRGBout->set(mOut, tStamp);
	}

	void w_ColorConvert::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
