/*
 * w_Crop.cpp
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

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
		const json &j = *m_pJ;

		jKv<int>(j, "vRoi", m_vRoi);

		return true;
	}

	bool w_Crop::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		j["vRoi"] = {m_vRoi.x(), m_vRoi.y(), m_vRoi.z(), m_vRoi.w()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Crop::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "d_RGBFrameIn", n);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		NULL_F(m_pRGBin);

		return true;
	}

	bool w_Crop::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Crop::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

	void w_Crop::filter(void)
	{
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		Rect r;
		r.x = constrain(m_vRoi.x(), 0, mIn.cols);
		r.y = constrain(m_vRoi.y(), 0, mIn.rows);
		r.width = m_vRoi.z() - r.x;
		r.height = m_vRoi.w() - r.y;

		m_vSizeRGB.x() = r.width;
		m_vSizeRGB.y() = r.height;

		m_pRGBout->set(mIn(r), tStamp);
	}

}
