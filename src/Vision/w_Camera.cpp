/*
 * w_Camera.cpp
 *
 *  Created on: Aug 22, 2015
 *      Author: yankai
 */

#include "w_Camera.h"

namespace kai
{

	w_Camera::w_Camera()
	{
	}

	w_Camera::~w_Camera()
	{
		close();
	}

	bool w_Camera::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "deviceID", m_deviceID);

		return true;
	}

	bool w_Camera::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		j["deviceID"] = m_deviceID;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Camera::open(void)
	{
		IF_F(!check());
		OPENKAI_RETURN_IF(m_bOpened, true);

		m_camera.open(m_deviceID);
		if (!m_camera.isOpened())
		{
			LOG_E("Cannot open camera: " + i2str(m_deviceID));
			return false;
		}

		m_camera.set(CAP_PROP_FRAME_WIDTH, m_vSizeRGB.x());
		m_camera.set(CAP_PROP_FRAME_HEIGHT, m_vSizeRGB.y());
		m_camera.set(CAP_PROP_FPS, m_pT->getTargetFPS());

		m_bOpened = true;
		return true;
	}

	void w_Camera::close(void)
	{
		this->w_RGBBase::close();
		m_camera.release();
	}

	bool w_Camera::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_Camera::update(void)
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

			Mat m;
			if (m_camera.read(m) && m_pRGBout)
			{
				m_pRGBout->set(m);
			}
		}
	}

}
