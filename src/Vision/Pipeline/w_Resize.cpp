// w_Resize.cpp
// Created on: April 23, 2019
// Author: yankai

#include "w_Resize.h"

namespace kai
{

	w_Resize::w_Resize()
	{
	}

	w_Resize::~w_Resize()
	{
	}

	bool w_Resize::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());

		return true;
	}

	bool w_Resize::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Resize::link(InstanceMgr *pM)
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

	bool w_Resize::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Resize::filter(void)
	{
		Mat mOut;
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		cv::resize(mIn, mOut, cv::Size(m_vSizeRGB.x(), m_vSizeRGB.y()));
		m_pRGBout->set(mOut, tStamp);
	}

	void w_Resize::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
