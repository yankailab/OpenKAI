/*
 * w_ImgFile.cpp
 *
 *  Created on: Aug 5, 2018
 *      Author: yankai
 */

#include "w_ImgFile.h"

namespace kai
{

	w_ImgFile::w_ImgFile()
	{
	}

	w_ImgFile::~w_ImgFile()
	{
	}

	bool w_ImgFile::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "file", m_file);

		return true;
	}

	bool w_ImgFile::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		j["file"] = m_file;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ImgFile::open(void)
	{
		Mat m = imread(m_file);
		if (m.empty())
		{
			LOG_E("Cannot open file: " + m_file);
			return false;
		}

		if (m_pRGBout)
		{
			m_pRGBout->set(m);
		}
		m_vSizeRGB.x() = m.cols;
		m_vSizeRGB.y() = m.rows;

		m_bOpened = true;
		return true;
	}

	bool w_ImgFile::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_ImgFile::update(void)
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
		}
	}

}
