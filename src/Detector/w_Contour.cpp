// w_Contour.cpp
// Created on: Jan 18, 2019
// Author: yankai

#include "w_Contour.h"

namespace kai
{

	w_Contour::w_Contour()
	{
	}

	w_Contour::~w_Contour()
	{
	}

	bool w_Contour::loadConfig(void)
	{
		IF_F(!this->w_DetectorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "mode", m_mode);
		jKv(config, "method", m_method);

		return true;
	}

	bool w_Contour::saveConfig(bool bExport)
	{
		IF_F(!w_DetectorBase::saveConfig(false));

		json &config = *m_pJ;
		config["mode"] = m_mode;
		config["method"] = m_method;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_Contour::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_Contour::check(void)
	{
		return this->w_DetectorBase::check();
	}

	void w_Contour::detect(void)
	{
		IF_(!check());

		Mat mBGR;
		const uint64_t tStamp = m_pRGBin->get(mBGR);

		IF_(tStamp == m_tLastInput);
		m_tLastInput = tStamp;

		IF_(mBGR.empty());
		m_pBBout->setContainerDim(Vector3f(mBGR.cols, mBGR.rows, 0));
		vector<vector<Point>> vvContours;
		findContours(mBGR, vvContours, m_mode, m_method);

		const string className = getClassName(0);
		const string name = className.empty() ? "contour" : className;
		vector<BBOX_OBJ> vBB;
		for (size_t i = 0; i < vvContours.size(); i++)
		{
			vector<Point> vPoly;
			approxPolyDP(vvContours[i], vPoly, 3, true);
			Rect rect = boundingRect(vPoly);

			BBOX_OBJ bb;
			bb.setType(obj_bbox);
			bb.setPos(Vector3f(rect.x, rect.y, 0));
			bb.setDim(Vector3f(rect.width, rect.height, 0));
			bb.addClass(0, name);

			vBB.push_back(bb);
		}

		m_pBBout->add(vBB, tStamp);
	}

	void w_Contour::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			detect();

			OPENKAI_ON_PAUSE;
		}
	}
}
