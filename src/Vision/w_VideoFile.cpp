// w_VideoFile.cpp
// Created on: Aug 5, 2018
// Author: yankai

#include "w_VideoFile.h"

namespace kai
{

	w_VideoFile::w_VideoFile()
	{
	}

	w_VideoFile::~w_VideoFile()
	{
	}

	bool w_VideoFile::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "videoFile", m_videoFile);

		return true;
	}

	bool w_VideoFile::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["videoFile"] = m_videoFile;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_VideoFile::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_VideoFile::close(void)
	{
		this->w_RGBBase::close();
		m_vc.release();
	}

	bool w_VideoFile::open(void)
	{
		m_vc.open(m_videoFile);
		if (!m_vc.isOpened())
		{
			LOG_E("Cannot open file: " + m_videoFile);
			return false;
		}

		m_vc.set(CAP_PROP_FRAME_WIDTH, m_vSizeRGB.x());
		m_vc.set(CAP_PROP_FRAME_HEIGHT, m_vSizeRGB.y());
		m_vc.set(CAP_PROP_FPS, m_pT->getTargetFPS());

		Mat cMat;
		while (!m_vc.read(cMat))
		{
			;
		}

		m_vSizeRGB.x() = cMat.cols;
		m_vSizeRGB.y() = cMat.rows;

		m_bOpened = true;
		return true;
	}

	void w_VideoFile::update(void)
	{
		while (m_pT->bRun())
		{
			if (!m_bOpened)
			{
				if (!open())
				{
					m_pT->sleepT(kNsPerSec);
					continue;
				}
			}

			m_pT->autoFPS();

			Mat mCam;
			while (!m_vc.read(mCam))
			{
				;
			}
			if (m_pRGBout)
			{
				m_pRGBout->set(mCam);
			}
		}
	}

}
