// w_Morphology.cpp
// Created on: March 11, 2019
// Author: yankai

#include "w_Morphology.h"

namespace kai
{

	w_Morphology::w_Morphology()
	{
	}

	w_Morphology::~w_Morphology()
	{
	}

	bool w_Morphology::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		m_vFilter.clear();
		const json *pJF = jK(config, "filters");
		OPENKAI_RETURN_IF(!pJF || !pJF->is_object(), true);
		const json &jF = *pJF;

		for (auto it = jF.begin(); it != jF.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			IMG_MORPH morphology;
			morphology.init();
			morphology.m_name = it.key();
			jKv(jEntry, "morphOp", morphology.m_morphOp);
			jKv(jEntry, "nItr", morphology.m_nItr);
			jKv(jEntry, "kShape", morphology.m_kShape);
			jKv(jEntry, "kW", morphology.m_kW);
			jKv(jEntry, "kH", morphology.m_kH);
			jKv(jEntry, "aX", morphology.m_aX);
			jKv(jEntry, "aY", morphology.m_aY);
			morphology.updateKernel();

			m_vFilter.push_back(morphology);
		}

		return true;
	}

	bool w_Morphology::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		for (const IMG_MORPH &filter : m_vFilter)
		{
			json &jFilter = config["filters"][filter.m_name];
			jFilter["morphOp"] = filter.m_morphOp;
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

	bool w_Morphology::link(InstanceMgr *pM)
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

	bool w_Morphology::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Morphology::filter(void)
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
			IMG_MORPH *pM = &m_vFilter[i];

			cv::morphologyEx(*pM1, *pM2,
			                 pM->m_morphOp,
			                 pM->m_kernel,
			                 cv::Point(pM->m_aX, pM->m_aY),
			                 pM->m_nItr);

			pM1 = pM2;
			pM2 = (pM2 == &m1) ? &m2 : &m1;
		}

		m_pRGBout->set(*pM1, tStamp);
	}

	void w_Morphology::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
