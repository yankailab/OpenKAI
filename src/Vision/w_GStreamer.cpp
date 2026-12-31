// w_GStreamer.cpp
// Created on: Dec 21, 2017
// Author: yankai

#include "w_GStreamer.h"

namespace kai
{

	w_GStreamer::w_GStreamer()
	{
	}

	w_GStreamer::~w_GStreamer()
	{
		close();
	}

	bool w_GStreamer::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "pipeline", m_pipeline);
		jKv(config, "nInitRead", m_nInitRead);

		return true;
	}

	bool w_GStreamer::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["pipeline"] = m_pipeline;
		config["nInitRead"] = m_nInitRead;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_GStreamer::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_GStreamer::open(void)
	{
		m_gst.open(m_pipeline, CAP_GSTREAMER);
		if (!m_gst.isOpened())
		{
			LOG_E("Cannot open gst pipeline: " + m_pipeline);
			return false;
		}

		Mat mCam;
		for (int i = 0; i < m_nInitRead; i++)
		{
			while (!m_gst.read(mCam))
			{
				;
			}
		}

		if (m_pRGBout)
		{
			m_pRGBout->set(mCam);
		}

		m_vSizeRGB.x() = mCam.cols;
		m_vSizeRGB.y() = mCam.rows;

		m_bOpened = true;
		return true;
	}

	void w_GStreamer::close(void)
	{
		this->w_RGBBase::close();
		m_gst.release();
	}

	void w_GStreamer::update(void)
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
			while (!m_gst.read(mCam))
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
