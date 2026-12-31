// w_D2RGB.cpp
// Created on: April 23, 2019
// Author: yankai

#include "w_D2RGB.h"
#include "../../Utility/utilCV.h"

namespace kai
{

	w_D2RGB::w_D2RGB()
	{
	}

	w_D2RGB::~w_D2RGB()
	{
	}

	bool w_D2RGB::loadConfig(void)
	{
		IF_F(!w_RGBDBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "nHistLev", m_nHistLev);
		jKv(config, "iHistFrom", m_iHistFrom);
		jKv(config, "minHistD", m_minHistD);
		jKv(config, "bMeasure", m_bMeasure);
		m_tLastInput = 0;

		return true;
	}

	bool w_D2RGB::saveConfig(bool bExport)
	{
		IF_F(!w_RGBDBase::saveConfig(false));

		json &config = *m_pJ;
		config["nHistLev"] = m_nHistLev;
		config["iHistFrom"] = m_iHistFrom;
		config["minHistD"] = m_minHistD;
		config["bMeasure"] = m_bMeasure;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_D2RGB::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBDBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_RGBFrameDepthIn", instanceName);
		m_pDin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pDin);

		return true;
	}

	bool w_D2RGB::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_D2RGB::draw(void *pMat)
	{
		NULL_(pMat);
		IF_(!check());

		if (m_bMeasure)
		{
			Mat *pM = static_cast<Mat *>(pMat);
			IF_(pM->empty());

			Vector4f vRoi(0.4, 0.4, 0.6, 0.6);
			Vector4i bb = Vector4i::Zero();
			bb.x() = vRoi.x() * pM->cols;
			bb.y() = vRoi.y() * pM->rows;
			bb.z() = vRoi.z() * pM->cols;
			bb.w() = vRoi.w() * pM->rows;
			Rect rect = bb2Rect(bb);
			rectangle(*pM, rect, Scalar(128, 128, 128), 2);

			putText(*pM, f2str(depth(bb)),
					Point(rect.x + 15, rect.y + 25),
					FONT_HERSHEY_SIMPLEX, 0.6, Scalar(128, 128, 128), 2);
		}
	}

	float w_D2RGB::depth(const Vector4i &bb)
	{
		OPENKAI_RETURN_IF_NULL(m_pDin, -1);
		Mat mDepth;
		m_pDin->get(mDepth);
		OPENKAI_RETURN_IF(mDepth.empty() || mDepth.type() != CV_32FC1, -1);
		OPENKAI_RETURN_IF(m_nHistLev <= 0 || m_iHistFrom < 0 || m_iHistFrom >= m_nHistLev, -1);
		OPENKAI_RETURN_IF(!m_vRangeD.allFinite() || m_vRangeD.x() >= m_vRangeD.y(), -1);

		Rect rect = bb2Rect(bb) & Rect(0, 0, mDepth.cols, mDepth.rows);
		OPENKAI_RETURN_IF(rect.empty(), -1);
		Mat mRoi = mDepth(rect);
		Vector2f vRangeD = m_vRangeD;
		vector<int> vHistLev = {m_nHistLev};
		vector<float> vRange = {vRangeD.x(), vRangeD.y()};
		vector<int> vChannel = {0};

		vector<Mat> vRoi = {mRoi};
		Mat mHist;
		cv::calcHist(vRoi, vChannel, Mat(),
		             mHist, vHistLev, vRange,
		             false // accumulate
		);

		const int nMinHist = m_minHistD * mRoi.cols * mRoi.rows;
		int nPix = 0;
		int i;
		for (i = m_iHistFrom; i < m_nHistLev; i++)
		{
			nPix += static_cast<int>(mHist.at<float>(i));
			if (nPix >= nMinHist)
			{
				break;
			}
		}

		return (vRangeD.x() + ((static_cast<float>(i)) / static_cast<float>(m_nHistLev)) *
		                          (vRangeD.y() - vRangeD.x()));
	}

	void w_D2RGB::filter(void)
	{
		NULL_(m_pDin);

		Mat mDepth;
		const uint64_t tStamp = m_pDin->get(mDepth);
		IF_(!tStamp || tStamp <= m_tLastInput || mDepth.empty() || mDepth.type() != CV_32FC1);

		Mat mGray;
		Mat mRGB;
		cv::normalize(mDepth, mGray, 0, 255, cv::NORM_MINMAX, CV_8UC1);
		cv::applyColorMap(mGray, mRGB, cv::COLORMAP_JET);

		if (m_pRGBout)
		{
			m_pRGBout->set(mRGB, tStamp);
		}

		if (m_pDout)
		{
			m_pDout->set(mDepth, tStamp);
		}

		if (m_pRGBDout)
		{
			m_pRGBDout->set(mRGB, mDepth, tStamp);
		}

		m_tLastInput = tStamp;
	}

	void w_D2RGB::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}

}
