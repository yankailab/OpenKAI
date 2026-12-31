// w_Remap.cpp
// Created on: May 7, 2021
// Author: yankai

#include "w_Remap.h"
#include "../../Utility/utilCV.h"

namespace kai
{

	w_Remap::w_Remap()
	{
	}

	w_Remap::~w_Remap()
	{
	}

	bool w_Remap::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());

		return true;
	}

	bool w_Remap::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Remap::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		NULL_F(m_pRGBin);

		// n = "";
		// jKv(j, "fCalib", m_fCalib);
		// Mat mC, mD;
		// IF_F(!readCamMatrices(m_fCalib, &mC, &mD));
		// m_bReady = setCamMat(mC, mD);

		return true;
	}

	bool w_Remap::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_Remap::setCamMat(const Mat &mC, const Mat &mD)
	{
		IF_F(mC.empty() || mD.empty());

		m_mC = mC;
		m_mD = mD;
		return scaleCamMat();
	}

	bool w_Remap::scaleCamMat(void)
	{
		cv::Size size(m_vSizeRGB.x(), m_vSizeRGB.y());
		// IF_F(!scaleCamMatrices(s,
		// 					   m_mC,
		// 					   m_mD,
		// 					   &m_mCscaled));

		initUndistortRectifyMap(m_mCscaled, m_mD, Mat(), m_mCscaled, size, CV_16SC2, m_m1, m_m2);

		return true;

		// IF_F(m_mC.empty() || m_mD.empty());
		// cv::Size s(m_vSize.x(), m_vSize.y());
		// Mat mCs;
		// m_mC.copyTo(mCs);
		// mCs.at<double>(0, 0) *= (double)s.width;  //Fx
		// mCs.at<double>(1, 1) *= (double)s.height; //Fy
		// mCs.at<double>(0, 2) *= (double)s.width;  //Cx
		// mCs.at<double>(1, 2) *= (double)s.height; //Cy
		// m_mCscaled = getOptimalNewCameraMatrix(mCs, m_mD, s, 1, s, 0);
		// return true;
	}

	Vector2d w_Remap::getF(void)
	{
		Vector2d vF = {0, 0};
		OPENKAI_RETURN_IF(m_mCscaled.empty(), vF);

		vF.x() = m_mCscaled.at<double>(0, 0);
		vF.y() = m_mCscaled.at<double>(1, 1);
		return vF;
	}

	Vector2d w_Remap::getC(void)
	{
		Vector2d vC = {0, 0};
		OPENKAI_RETURN_IF(m_mCscaled.empty(), vC);

		vC.x() = m_mCscaled.at<double>(0, 2);
		vC.y() = m_mCscaled.at<double>(1, 2);
		return vC;
	}

	Vector2f w_Remap::getFf(void)
	{
		Vector2f vF = {0, 0};
		OPENKAI_RETURN_IF(m_mCscaled.empty(), vF);

		vF.x() = static_cast<float>(m_mCscaled.at<double>(0, 0));
		vF.y() = static_cast<float>(m_mCscaled.at<double>(1, 1));
		return vF;
	}

	Vector2f w_Remap::getCf(void)
	{
		Vector2f vC = {0, 0};
		OPENKAI_RETURN_IF(m_mCscaled.empty(), vC);

		vC.x() = static_cast<float>(m_mCscaled.at<double>(0, 2));
		vC.y() = static_cast<float>(m_mCscaled.at<double>(1, 2));
		return vC;
	}

	Mat w_Remap::mC(void)
	{
		return m_mC;
	}

	Mat w_Remap::mCscaled(void)
	{
		return m_mCscaled;
	}

	Mat w_Remap::mD(void)
	{
		return m_mD;
	}

	void w_Remap::filter(void)
	{
		Mat mOut;
		NULL_(m_pRGBout);
		NULL_(m_pRGBin);
		Mat mIn;
		const uint64_t tStamp = m_pRGBin->get(mIn);
		IF_(mIn.empty());

		if (!m_bReady || mIn.size() != cv::Size(m_vSizeRGB.x(), m_vSizeRGB.y()))
		{
			cv::Size inputSize = mIn.size();
			m_vSizeRGB.x() = inputSize.width;
			m_vSizeRGB.y() = inputSize.height;
			m_bReady = scaleCamMat();
		}

		if (m_bReady)
		{
			cv::remap(mIn, mOut, m_m1, m_m2, cv::INTER_LINEAR);
		}
		else
		{
			mOut = mIn;
		}
		m_pRGBout->set(mOut, tStamp);
	}

	// void w_Remap::updateCamMat(void)
	// {
	// 	Kiss *pKf = new Kiss();
	// 	if (parseKiss(m_fCalib, pKf))
	// 	{
	// 		Kiss* pK = pKf->child("calib");
	// 		IF_d_(pK->empty(), DEL(pKf));

	// 		Mat mC = Mat::zeros(3, 3, CV_64FC1);
	// 		= j.value("Fx", &mC.at<double>(0, 0));
	// 		= j.value("Fy", &mC.at<double>(1, 1));
	// 		= j.value("Cx", &mC.at<double>(0, 2));
	// 		= j.value("Cy", &mC.at<double>(1, 2));
	// 		mC.at<double>(2, 2) = 1.0;

	// 		Mat mD = Mat::zeros(1, 5, CV_64FC1);
	// 		= j.value("k1", &mD.at<double>(0, 0));
	// 		= j.value("k2", &mD.at<double>(0, 1));
	// 		= j.value("p1", &mD.at<double>(0, 2));
	// 		= j.value("p2", &mD.at<double>(0, 3));
	// 		= j.value("k3", &mD.at<double>(0, 4));

	// 		m_bReady = setCamMatrices(mC, mD);
	// 	}
	// 	DEL(pKf);
	// }

	void w_Remap::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			filter();
		}
	}
}
