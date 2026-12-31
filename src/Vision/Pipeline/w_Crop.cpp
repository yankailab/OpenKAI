// w_Crop.cpp
// Created on: April 23, 2019
// Author: yankai

#include "w_Crop.h"

namespace kai
{

	w_Crop::w_Crop()
	{
		m_vRoi.setZero();
	}

	w_Crop::~w_Crop()
	{
	}

	bool w_Crop::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv<int>(config, "vRoi", m_vRoi);

		return true;
	}

	bool w_Crop::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["vRoi"] = {m_vRoi.x(), m_vRoi.y(), m_vRoi.z(), m_vRoi.w()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Crop::link(InstanceMgr *pM)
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

	bool w_Crop::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Crop::filter(void)
	{
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		Rect rect;
		rect.x = constrain(m_vRoi.x(), 0, mIn.cols);
		rect.y = constrain(m_vRoi.y(), 0, mIn.rows);
		rect.width = m_vRoi.z() - rect.x;
		rect.height = m_vRoi.w() - rect.y;

		m_vSizeRGB.x() = rect.width;
		m_vSizeRGB.y() = rect.height;

		m_pRGBout->set(mIn(rect), tStamp);
	}

	void w_Crop::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
