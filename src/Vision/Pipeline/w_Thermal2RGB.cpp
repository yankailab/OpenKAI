/*
 * w_Thermal2RGB.cpp
 *
 *  Created on: April 23, 2019
 *      Author: yankai
 */

#include "w_Thermal2RGB.h"

namespace kai
{

	w_Thermal2RGB::w_Thermal2RGB()
	{
		m_vTrange = Vector2f(0, 40);
	}

	w_Thermal2RGB::~w_Thermal2RGB()
	{
	}

	bool w_Thermal2RGB::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &j = *m_pJ;

		jKv<float>(j, "vTrange", m_vTrange);

		return true;
	}

	bool w_Thermal2RGB::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		j["vTrange"] = {m_vTrange.x(), m_vTrange.y()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Thermal2RGB::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "d_RGBFrameIn", n);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		NULL_F(m_pRGBin);

		return true;
	}

	bool w_Thermal2RGB::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Thermal2RGB::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

	void w_Thermal2RGB::filter(void)
	{
		Mat mOut;
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mT;
		const uint64_t tStamp = m_pRGBin->get(mT);
		IF_(mT.empty());
		IF_(mT.type() != CV_32FC1);

		Mat mClip;
		cv::min(cv::max(mT, m_vTrange.x()), m_vTrange.y(), mClip);

		Mat mGray;
		float tR = m_vTrange.y() - m_vTrange.x();
		mClip.convertTo(mGray, CV_8UC1, 255.0 / tR, -m_vTrange.x() * 255.0 / tR);

		cv::applyColorMap(mGray, mOut, cv::COLORMAP_JET);
		m_pRGBout->set(mOut, tStamp);
	}

	void w_Thermal2RGB::jsonCmd(const json &j, void *pJSONbase)
	{
		string cmd;
		IF_(!jKv(j, "cmd", cmd));

		if (cmd == "setThermal")
		{
			jKv<float>(j, "vTrange", m_vTrange);
		}

		this->w_RGBBase::jsonCmd(j, pJSONbase);
	}

}
