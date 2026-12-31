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
		const json &j = *m_pJ;

		jKv(j, "dict", m_dict);
		m_dictionary = aruco::getPredefinedDictionary(m_dict);
		m_detector.setDictionary(m_dictionary);
		jKv(j, "realSize", m_realSize);

		return true;
	}

	bool w_ArUco::saveConfig(bool bExport)
	{
		IF_F(!w_DetectorBase::saveConfig(false));

		json &j = *m_pJ;
		j["dict"] = m_dict;
		j["realSize"] = m_realSize;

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

		Mat m;
		const uint64_t tStamp = m_pRGBin->get(m);
		IF_(tStamp == m_tLastInput);
		m_tLastInput = tStamp;
		IF_(m.empty());
		m_pBBout->setContainerDim(Vector3f(m.cols, m.rows, 0));
		vector<int> vID;
		vector<vector<Point2f>> vvCorner;
		m_detector.detectMarkers(m, vvCorner, vID);
		vector<Vec3d> vvR;
		vector<Vec3d> vvT;

		vector<BBOX_OBJ> vBB;
		for (size_t i = 0; i < vID.size(); i++)
		{
			// bbox
			Point2f pLT = vvCorner[i][0];
			Point2f pRT = vvCorner[i][1];
			Point2f pRB = vvCorner[i][2];
			Point2f pLB = vvCorner[i][3];

			// center position
			float cx = static_cast<float>(pLT.x + pRT.x + pRB.x + pLB.x) * 0.25;
			float cy = static_cast<float>(pLT.y + pRT.y + pRB.y + pLB.y) * 0.25;

			// radius
			float dx = cx - pLT.x;
			float dy = cy - pLT.y;
			float r = sqrt(dx * dx + dy * dy);

			// angle in deg
			dx = pLB.x - pLT.x;
			dy = pLB.y - pLT.y;
			float a = -std::atan2(dx, dy) * RAD_2_DEG + 180.0;

			// vertices
			Vector2f pV[4];
			for (int j = 0; j < 4; j++)
			{
				pV[j].x() = vvCorner[i][j].x;
				pV[j].y() = vvCorner[i][j].y;
			}

			BBOX_OBJ bb;
			bb.setType(obj_tag);
			bb.setPos(Vector3f(cx, cy, a));
			bb.setDim(Vector3f(r, 0, 0));
			const string name = getClassName(vID[i]);
			bb.addClass(vID[i], name.empty() ? "tag " + i2str(vID[i]) : name);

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
