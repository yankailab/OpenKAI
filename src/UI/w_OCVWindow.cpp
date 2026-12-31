// w_OCVWindow.cpp
// Created on: Dec 7, 2016
// Author: Kai Yan

#include "w_OCVWindow.h"

namespace kai
{

	w_OCVWindow::w_OCVWindow()
	{
	}

	w_OCVWindow::~w_OCVWindow()
	{
	}

	bool w_OCVWindow::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "bFullScreen", m_bFullScreen);
		jKv<int>(config, "vSize", m_vSize);

		IF_Le_F(m_vSize.x() <= 0 || m_vSize.y() <= 0, "Window size too small");

		string wn = this->getName();
		if (m_bFullScreen)
		{
			namedWindow(wn, WINDOW_NORMAL);
			setWindowProperty(wn, WND_PROP_FULLSCREEN, WINDOW_FULLSCREEN);
		}
		else
		{
			namedWindow(wn, WINDOW_AUTOSIZE);
		}

		jKv<int>(config, "vSize", m_vSize);
		IF_Le_F(m_vSize.x() <= 0 || m_vSize.y() <= 0, "Invalid GStreamer output size");

		// optional Gstreamer output
		jKv(config, "gstOutput", m_gstOutput);
		if (!m_gstOutput.empty())
		{
			if (!m_gst.open(m_gstOutput,
			                CAP_GSTREAMER,
			                0,
			                m_pT->getTargetFPS(),
			                cv::Size(m_vSize.x(), m_vSize.y()),
			                true))
			{
				LOG_E("Cannot open GStreamer output");
				return false;
			}
		}

		return true;
	}

	bool w_OCVWindow::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["bFullScreen"] = m_bFullScreen;
		config["vSize"] = {m_vSize.x(), m_vSize.y()};
		config["gstOutput"] = m_gstOutput;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_OCVWindow::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pRGBin, "d_RGBFrameIn not found: " + instanceName);

		jKv(config, "d_BBoxStreamIn", instanceName);
		m_pBBoxin =
		    dynamic_cast<d_BBoxStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));

		return true;
	}

	bool w_OCVWindow::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_OCVWindow::check(void)
	{
		NULL_F(m_pRGBin);

		return w_ModuleBase::check();
	}

	void w_OCVWindow::updateWindow(void)
	{
		IF_(!check());

		Mat mShow;
		m_pRGBin->get(mShow);
		IF_(mShow.empty());

		if (m_pBBoxin)
		{
			vector<BBOX_OBJ> vBB;
			m_pBBoxin->get(vBB);

			for (const BBOX_OBJ &bb : vBB)
			{
				const Vector4f bounds = bb.getBB2D();
				rectangle(mShow,
				          Point(cvRound(bounds.x()), cvRound(bounds.y())),
				          Point(cvRound(bounds.z()), cvRound(bounds.w())),
				          Scalar(0, 255, 0), 2, LINE_8);

				const string &name = bb.getTopClassName();
				if (!name.empty())
				{
					const cv::Size textSize =
					    getTextSize(name, FONT_HERSHEY_SIMPLEX, 0.5, 1, nullptr);
					const Point textOrigin(
					    std::max(0, cvRound(bounds.x()) + 2),
					    std::max(textSize.height, cvRound(bounds.y()) + textSize.height + 2));
					putText(mShow, name, textOrigin, FONT_HERSHEY_SIMPLEX, 0.5,
							Scalar(0, 255, 0), 1, LINE_8);
				}
			}
		}

		if (m_gst.isOpened())
		{
			m_gst << mShow;
		}

		// autoFPS() controls the refresh rate. Keep event handling short because
		// HighGUI serializes these calls across all preview windows.
		imshow(this->getName(), mShow);
		waitKey(1);
	}

	void w_OCVWindow::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateWindow();
		}
	}

}
