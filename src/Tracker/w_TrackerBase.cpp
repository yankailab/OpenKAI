// w_TrackerBase.cpp
// Created on: Aug 28, 2018
// Author: yankai

#include "w_TrackerBase.h"
#include "../UI/w_Console.h"

namespace kai
{

	w_TrackerBase::w_TrackerBase()
	{
		m_bb.setZero();
	}

	w_TrackerBase::~w_TrackerBase()
	{
	}

	bool w_TrackerBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "trackerType", m_trackerType);
		jKv(config, "margin", m_margin);

		return true;
	}

	bool w_TrackerBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["trackerType"] = m_trackerType;
		config["margin"] = m_margin;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_TrackerBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(m_pRGBin == nullptr, "d_RGBFrameIn not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_BBoxStreamOut", instanceName);
		m_pBBout =
		    dynamic_cast<d_BBoxStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(m_pBBout == nullptr, "d_BBoxStreamOut not found: " + instanceName);

		return true;
	}

	void w_TrackerBase::update(void)
	{
	}

	bool w_TrackerBase::check(void)
	{
		NULL_F(m_pRGBin);
		NULL_F(m_pBBout);

		return this->w_ModuleBase::check();
	}

	void w_TrackerBase::draw(void *pMat)
	{
		NULL_(pMat);
		IF_(!check());

		Mat *pM = static_cast<Mat *>(pMat);
		IF_(pM->empty());

		std::lock_guard lock(m_mutex);
		Scalar col;
		if (m_trackState == track_init)
		{
			col = Scalar(0, 255, 255);
			rectangle(*pM, m_newBB, col, 2);
		}
		else if (m_trackState == track_update)
		{
			col = Scalar(0, 255, 0);
			rectangle(*pM, m_rBB, col, 2);
		}
	}

	void w_TrackerBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		std::lock_guard lock(m_mutex);
		w_Console *pC = static_cast<w_Console *>(pConsole);
		string msg = "Stop";
		if (m_trackState == track_init)
		{
			msg = "Init";
		}
		else if (m_trackState == track_update)
		{
			msg = "Update";
		}

		pC->addMsg(msg, 1);
		pC->addMsg("Tracking pos = (" + f2str(((m_bb.x() + m_bb.z()) / 2)) + ", " +
		           f2str(((m_bb.y() + m_bb.w()) / 2)) + ")");
	}

	void w_TrackerBase::createTracker(void)
	{
	}

	bool w_TrackerBase::startTrack(const Vector4f &bb)
	{
		NULL_F(m_pRGBin);
		NULL_F(m_pBBout);
		IF_F(!bb.allFinite());
		std::lock_guard lock(m_mutex);
		Mat image;
		m_pRGBin->get(image);
		IF_F(image.empty());

		const float mBig = 1.0 + m_margin;
		const float mSmall = 1.0 - m_margin;
		Vector4f target = bb;
		target.x() = constrain(target.x() * mSmall, 0.0f, 1.0f);
		target.y() = constrain(target.y() * mSmall, 0.0f, 1.0f);
		target.z() = constrain(target.z() * mBig, 0.0f, 1.0f);
		target.w() = constrain(target.w() * mBig, 0.0f, 1.0f);
		IF_F(target.z() <= target.x() || target.w() <= target.y());

		Rect rBB = bb2Rect(bbScale(target, image.cols, image.rows));
		IF_F(rBB.width <= 0 || rBB.height <= 0);
		m_newBB = rBB;
		m_iSet++;
		m_trackState = track_init;
		return true;
	}

	void w_TrackerBase::stopTrack(void)
	{
		std::lock_guard lock(m_mutex);
		m_trackState = track_stop;
		m_iInit = m_iSet; // Cancel a pending initialization, too.
		m_bb.setZero();
	}

}
