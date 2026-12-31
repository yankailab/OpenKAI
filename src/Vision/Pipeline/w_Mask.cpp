// w_Mask.cpp
// Created on: July 2, 2020
// Author: yankai

#include "w_Mask.h"

namespace kai
{

	w_Mask::w_Mask()
	{
	}

	w_Mask::~w_Mask()
	{
	}

	bool w_Mask::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());

		return true;
	}

	bool w_Mask::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Mask::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;
		instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pRGBin);

		instanceName = "";
		jKv(config, "d_RGBFrameMaskIn", instanceName);
		m_pMaskin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pMaskin);

		return true;
	}

	bool w_Mask::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Mask::filter(void)
	{
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		NULL_(m_pMaskin);

		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());
		Mat mMask;
		m_pMaskin->get(mMask);
		IF_(mMask.empty());

		Mat mBg;

		mIn.copyTo(mBg, mMask);

		m_pRGBout->set(mBg, tStamp);
	}

	void w_Mask::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
