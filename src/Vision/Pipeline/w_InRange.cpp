// w_InRange.cpp
// Created on: April 23, 2019
// Author: yankai

#include "w_InRange.h"

namespace kai
{

	w_InRange::w_InRange()
	{
		m_vL = Vector3i(0, 0, 0);
		m_vH = Vector3i(255, 255, 255);
	}

	w_InRange::~w_InRange()
	{
	}

	bool w_InRange::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv<int>(config, "vL", m_vL);
		jKv<int>(config, "vH", m_vH);

		return true;
	}

	bool w_InRange::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["vL"] = {m_vL.x(), m_vL.y(), m_vL.z()};
		config["vH"] = {m_vH.x(), m_vH.y(), m_vH.z()};

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_InRange::link(InstanceMgr *pM)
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

	bool w_InRange::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_InRange::filter(void)
	{
		Mat mOut;
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		cv::inRange(mIn,
		            cv::Scalar(m_vL.x(), m_vL.y(), m_vL.z()),
		            cv::Scalar(m_vH.x(), m_vH.y(), m_vH.z()), mOut);
		m_pRGBout->set(mOut, tStamp);
	}

	void w_InRange::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
