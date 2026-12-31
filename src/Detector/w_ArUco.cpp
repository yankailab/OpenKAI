// w_ArUco.cpp
// Created on: June 15, 2018
// Author: yankai

#include "w_ArUco.h"

#include <cmath>

namespace kai
{

	w_ArUco::w_ArUco()
	{
	}

	w_ArUco::~w_ArUco()
	{
	}

	bool w_ArUco::loadConfig(void)
	{
		IF_F(!this->w_DetectorBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "dict", m_dict);
		m_dictionary = aruco::getPredefinedDictionary(m_dict);
		m_detector.setDictionary(m_dictionary);
		jKv(config, "realSize", m_realSize);

		return true;
	}

	bool w_ArUco::saveConfig(bool bExport)
	{
		IF_F(!w_DetectorBase::saveConfig(false));

		json &config = *m_pJ;
		config["dict"] = m_dict;
		config["realSize"] = m_realSize;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_ArUco::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_ArUco::check(void)
	{
		NULL_F(m_pRGBin);

		return this->w_DetectorBase::check();
	}

	void w_ArUco::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_DetectorBase::console(pConsole);
		IF_(!check());
	}

	void w_ArUco::detect(void)
	{
		IF_(!check());

		Mat image;
		const uint64_t tStamp = m_pRGBin->get(image);
		IF_(tStamp == m_tLastInput);
		m_tLastInput = tStamp;
		IF_(image.empty());
		m_pBBout->setContainerDim(Vector3f(image.cols, image.rows, 0));
		vector<int> vID;
		vector<vector<Point2f>> vvCorner;
		m_detector.detectMarkers(image, vvCorner, vID);
		vector<Vec3d> vvR;
		vector<Vec3d> vvT;

		vector<BBOX_OBJ> vBB;
		for (size_t markerIdx = 0; markerIdx < vID.size(); markerIdx++)
		{
			// bbox
			Point2f pLT = vvCorner[markerIdx][0];
			Point2f pRT = vvCorner[markerIdx][1];
			Point2f pRB = vvCorner[markerIdx][2];
			Point2f pLB = vvCorner[markerIdx][3];

			// center position
			float cx = static_cast<float>(pLT.x + pRT.x + pRB.x + pLB.x) * 0.25;
			float cy = static_cast<float>(pLT.y + pRT.y + pRB.y + pLB.y) * 0.25;

			// radius
			float dx = cx - pLT.x;
			float dy = cy - pLT.y;
			float radius = sqrt(dx * dx + dy * dy);

			// angle in deg
			dx = pLB.x - pLT.x;
			dy = pLB.y - pLT.y;
			float angleDeg = -std::atan2(dx, dy) * RAD_2_DEG + 180.0;

			// vertices
			Vector2f pV[4];
			for (int j = 0; j < 4; j++)
			{
				pV[j].x() = vvCorner[markerIdx][j].x;
				pV[j].y() = vvCorner[markerIdx][j].y;
			}

			BBOX_OBJ bb;
			bb.setType(obj_tag);
			bb.setPos(Vector3f(cx, cy, angleDeg));
			bb.setDim(Vector3f(radius, 0, 0));
			const string name = getClassName(vID[markerIdx]);
			bb.addClass(vID[markerIdx], name.empty() ? "tag " + i2str(vID[markerIdx]) : name);

			vBB.push_back(bb);
		}

		m_pBBout->add(vBB, tStamp);
	}

	void w_ArUco::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			detect();
		}
	}

}
