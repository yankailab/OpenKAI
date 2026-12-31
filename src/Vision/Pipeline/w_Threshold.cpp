// w_Threshold.cpp
// Created on: March 12, 2019
// Author: yankai

#include "w_Threshold.h"

namespace kai
{

	w_Threshold::w_Threshold()
	{
	}

	w_Threshold::~w_Threshold()
	{
	}

	bool w_Threshold::loadConfig(void)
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

			IMG_THRESHOLD threshold;
			threshold.init();
			threshold.m_name = it.key();
			jKv(jEntry, "type", threshold.m_type);
			jKv(jEntry, "vMax", threshold.m_vMax);
			jKv(jEntry, "bAutoThr", threshold.m_bAutoThr);
			jKv(jEntry, "thr", threshold.m_thr);
			jKv(jEntry, "method", threshold.m_method);
			jKv(jEntry, "thrType", threshold.m_thrType);
			jKv(jEntry, "blockSize", threshold.m_blockSize);
			jKv(jEntry, "c", threshold.m_c);

			m_vFilter.push_back(threshold);
		}

		return true;
	}

	bool w_Threshold::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		for (const IMG_THRESHOLD &filter : m_vFilter)
		{
			json &jFilter = config["filters"][filter.m_name];
			jFilter["type"] = filter.m_type;
			jFilter["vMax"] = filter.m_vMax;
			jFilter["bAutoThr"] = filter.m_bAutoThr;
			jFilter["thr"] = filter.m_thr;
			jFilter["method"] = filter.m_method;
			jFilter["thrType"] = filter.m_thrType;
			jFilter["blockSize"] = filter.m_blockSize;
			jFilter["c"] = filter.m_c;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Threshold::link(InstanceMgr *pM)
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

	bool w_Threshold::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Threshold::filter(void)
	{
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);

		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		Mat mGray;
		const Mat *pM1 = &mIn;
		if (mIn.type() != CV_8UC1)
		{
			cv::cvtColor(mIn, mGray, COLOR_RGB2GRAY);
			pM1 = &mGray;
		}

		Mat m1;
		Mat m2;
		Mat *pM2 = &m1;

		for (size_t filterIdx = 0; filterIdx < m_vFilter.size(); filterIdx++)
		{
			IMG_THRESHOLD *pI = &m_vFilter[filterIdx];

			if (pI->m_type == img_thr_adaptive)
			{
				cv::adaptiveThreshold(*pM1, *pM2,
				                      pI->m_vMax,
				                      pI->m_method,
				                      pI->m_thrType,
				                      pI->m_blockSize,
				                      pI->m_c);
			}
			else if (pI->m_type == img_thr)
			{
				if (pI->m_bAutoThr)
				{
					cv::threshold(*pM1, *pM2,
					              0,
					              255,
					              pI->m_thrType | THRESH_OTSU);
				}
				else
				{
					cv::threshold(*pM1, *pM2,
					              pI->m_thr,
					              pI->m_vMax,
					              pI->m_thrType);
				}
			}

			pM1 = pM2;
			pM2 = (pM2 == &m1) ? &m2 : &m1;
		}

		m_pRGBout->set(*pM1, tStamp);
	}

	void w_Threshold::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
