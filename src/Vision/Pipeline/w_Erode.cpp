/*
 * w_Erode.cpp
 *
 *  Created on: March 12, 2019
 *      Author: yankai
 */

#include "w_Erode.h"

namespace kai
{

	w_Erode::w_Erode()
	{
	}

	w_Erode::~w_Erode()
	{
	}

	bool w_Erode::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &j = *m_pJ;

		m_vFilter.clear();
		const json *pJF = jK(j, "filters");
		OPENKAI_RETURN_IF(!pJF || !pJF->is_object(), true);
		const json &jF = *pJF;

		for (auto it = jF.begin(); it != jF.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			IMG_ERODE e;
			e.init();
			e.m_name = it.key();
			jKv(jEntry, "nItr", e.m_nItr);
			jKv(jEntry, "kShape", e.m_kShape);
			jKv(jEntry, "kW", e.m_kW);
			jKv(jEntry, "kH", e.m_kH);
			jKv(jEntry, "aX", e.m_aX);
			jKv(jEntry, "aY", e.m_aY);
			e.updateKernel();

			m_vFilter.push_back(e);
		}

		return true;
	}

	bool w_Erode::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		for (const IMG_ERODE &filter : m_vFilter)
		{
			json &jFilter = j["filters"][filter.m_name];
			jFilter["nItr"] = filter.m_nItr;
			jFilter["kShape"] = filter.m_kShape;
			jFilter["kW"] = filter.m_kW;
			jFilter["kH"] = filter.m_kH;
			jFilter["aX"] = filter.m_aX;
			jFilter["aY"] = filter.m_aY;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Erode::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "d_RGBFrameIn", n);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		NULL_F(m_pRGBin);

		return true;
	}

	bool w_Erode::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Erode::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

	void w_Erode::filter(void)
	{
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		Mat m1;
		Mat m2;
		const Mat *pM1 = &mIn;
		Mat *pM2 = &m1;

		for (size_t i = 0; i < m_vFilter.size(); i++)
		{
			IMG_ERODE *pI = &m_vFilter[i];

			cv::erode(*pM1, *pM2,
					  pI->m_kernel,
					  cv::Point(pI->m_aX, pI->m_aY),
					  pI->m_nItr);

			pM1 = pM2;
			pM2 = (pM2 == &m1) ? &m2 : &m1;
		}

		m_pRGBout->set(*pM1, tStamp);
	}

}
