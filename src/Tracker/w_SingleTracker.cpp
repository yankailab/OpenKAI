// w_SingleTracker.cpp
// Created on: Aug 21, 2015
// Author: yankai

#include "w_SingleTracker.h"

namespace kai
{

	w_SingleTracker::w_SingleTracker()
	{
	}

	w_SingleTracker::~w_SingleTracker()
	{
		if (!m_pTracker.empty())
		{
			m_pTracker.release();
		}
	}

	bool w_SingleTracker::loadConfig(void)
	{
		IF_F(!this->w_TrackerBase::loadConfig());

		return true;
	}

	bool w_SingleTracker::saveConfig(bool bExport)
	{
		IF_F(!w_TrackerBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_SingleTracker::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_SingleTracker::createTracker(void)
	{
		// if (m_trackerType == "mil")
		// m_pTracker = TrackerMIL::create();
		// else if (m_trackerType == "goturn")
		// m_pTracker = TrackerGOTURN::create();
		// else if (m_trackerType == "csrt")
		// m_pTracker = TrackerCSRT::create();
		// else
		m_pTracker = TrackerKCF::create();
	}

	void w_SingleTracker::track(void)
	{
		IF_(!check());
		std::lock_guard lock(m_mutex);
		IF_(m_trackState == track_stop);

		Mat image;
		const uint64_t tStamp = m_pRGBin->get(image);
		if (image.empty())
		{
			m_trackState = track_stop;
			m_bb.setZero();
			return;
		}

		const bool bInit = m_iSet > m_iInit;
		IF_(!bInit && tStamp == m_tFrame);
		m_tFrame = tStamp;
		bool bTracked = false;
		try
		{
			if (bInit)
			{
				if (!m_pTracker.empty())
				{
					m_pTracker.release();
				}

				createTracker();
				m_rBB = m_newBB & Rect(0, 0, image.cols, image.rows);
				if (!m_pTracker.empty() && m_rBB.area() > 0)
				{
					m_pTracker->init(image, m_rBB);
					bTracked = true;
				}
				m_iInit = m_iSet;
			}
			else if (!m_pTracker.empty())
			{
				bTracked = m_pTracker->update(image, m_rBB);
			}
		}
		catch (const cv::Exception &)
		{
			bTracked = false;
			m_iInit = m_iSet;
		}
		m_rBB &= Rect(0, 0, image.cols, image.rows);
		bTracked = bTracked && m_rBB.area() > 0;

		m_trackState = bTracked ? track_update : track_stop;
		m_bb.setZero();
		if (bTracked)
		{
			BBOX_OBJ bb;
			bb.setType(obj_bbox);
			bb.setPos(Vector3f(m_rBB.x, m_rBB.y, 0));
			bb.setDim(Vector3f(m_rBB.width, m_rBB.height, 0));
			m_bb = bbScale(bb.getBB2D(), 1.0f / image.cols, 1.0f / image.rows);
			// A restart may initialize the same capture again; publish each capture once.
			if (tStamp != m_tPublished)
			{
				m_pBBout->setContainerDim(Vector3f(image.cols, image.rows, 0));
				m_pBBout->add({bb}, tStamp);
				m_tPublished = tStamp;
			}
		}
	}

	void w_SingleTracker::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			track();
		}
	}

}
