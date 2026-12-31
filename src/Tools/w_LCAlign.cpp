// w_LCAlign.cpp
// Created on: Mar 6, 2026
// Author: yankai

#include "w_LCAlign.h"
#include "../Universe/Geometry/PointCloud/w_PCLFile.h"

#include <cmath>

namespace kai
{

	w_LCAlign::w_LCAlign()
	{
		m_vCsize = Vector2i(640, 480);
		m_vCf = Vector2d(200.0, 200.0);
		m_vCc = Vector2d(320, 240);
		pthread_mutex_init(&m_mtxMat, nullptr);
	}

	w_LCAlign::~w_LCAlign()
	{
		pthread_mutex_destroy(&m_mtxMat);
	}

	bool w_LCAlign::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv<int>(config, "vCsize", m_vCsize);
		jKv<double>(config, "vCf", m_vCf);
		jKv<double>(config, "vCc", m_vCc);
		jKv(config, "aCdist", m_aCdist);
		jKv(config, "aCr", m_aCr);
		jKv(config, "aCt", m_aCt);

		jKv(config, "aIr", m_aIr);
		jKv(config, "aIt", m_aIt);

		updateMatrices();

		return true;
	}

	bool w_LCAlign::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		const json &config = *m_pJ;
		string instanceName;

		instanceName = "";
		jKv(config, "d_PCLFrameOut", instanceName);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_PCLFrameIn", instanceName);
		m_pPCLin = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pPCLin, "d_PCLFrameIn not found: " + instanceName);
		IF_Le_F(m_pPCLin == m_pPCLout, "d_PCLFrameIn must differ from d_PCLFrameOut");

		instanceName = "";
		jKv(config, "d_RGBFrameIn", instanceName);
		m_pRGBin = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!m_pRGBin, "d_RGBFrameIn not found: " + instanceName);

		return true;
	}

	bool w_LCAlign::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_LCAlign::check(void)
	{
		NULL_F(m_pPCLout);
		NULL_F(m_pPCLin);
		NULL_F(m_pRGBin);

		return this->w_ModuleBase::check();
	}

	void w_LCAlign::clear(void)
	{
		if (m_pPCLout)
		{
			m_pPCLout->set({});
		}
	}

	void w_LCAlign::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		string msg;
		pC->addMsg(msg);
	}

	void w_LCAlign::jsonCmd(const json &request, void *pJSONBase)
	{
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);

		string cmd;
		IF_(!jKv(request, "cmd", cmd));

		if (cmd == "setParams")
		{
			jKv<int>(request, "vCsize", m_vCsize);
			jKv<double>(request, "vCf", m_vCf);
			jKv<double>(request, "vCc", m_vCc);
			jKv(request, "aCdist", m_aCdist);
			jKv(request, "aCt", m_aCt);

			Vector3f vCr = Vector3f::Zero();
			if (jKv<float>(request, "vCr", vCr))
			{
				// TODO
			}

			updateMatrices();
		}
		else if (cmd == "update")
		{
			NULL_(pJb);

			json jr = json::object();
			jr["cmd"] = "update";
			jr["vCsize"] = {m_vCsize.x(), m_vCsize.y()};
			jr["vCf"] = {m_vCf.x(), m_vCf.y()};
			jr["vCc"] = {m_vCc.x(), m_vCc.y()};
			jr["aCdist"] = m_aCdist;
			jr["aCt"] = m_aCt;

			pJb->sendJson(jr);
		}
		else if (cmd == "saveCfg")
		{
			const bool bR = saveConfig(true);

			NULL_(pJb);
			json jr = json::object();
			jr["cmd"] = "saveCfg";
			jr["bSuccess"] = bR;
			pJb->sendJson(jr);
		}
		else if (cmd == "savePly")
		{
			string fPly;
			IF_(!jKv(request, "fNamePly", fPly));

			vector<GEOMETRY_POINT> points;
			if (m_pPCLout)
			{
				m_pPCLout->get(points, 0);
			}
			bool bR = m_pPCLout && w_PCLFile::savePLY(fPly, points);

			NULL_(pJb);
			json jr = json::object();
			jr["cmd"] = "savePly";
			jr["bSuccess"] = bR;
			pJb->sendJson(jr);
		}
	}

	bool w_LCAlign::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["vCsize"] = {m_vCsize.x(), m_vCsize.y()};
		config["vCf"] = {m_vCf.x(), m_vCf.y()};
		config["vCc"] = {m_vCc.x(), m_vCc.y()};
		config["aCdist"] = m_aCdist;
		config["aCr"] = m_aCr;
		config["aCt"] = m_aCt;
		config["aIr"] = m_aIr;
		config["aIt"] = m_aIt;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void w_LCAlign::updateMatrices(void)
	{
		pthread_mutex_lock(&m_mtxMat);

		// Camera matrix K
		m_mCam = (Mat_<float>(3, 3) << m_vCf.x(), 0.0, m_vCc.x(),
				  0.0, m_vCf.y(), m_vCc.y(),
				  0.0, 0.0, 1.0);

		// Distortion coefficients: [k1, k2, p1, p2, k3]
		m_mDistCoeffs = (Mat_<float>(1, 5) << m_aCdist[0],
		                 m_aCdist[1],
		                 m_aCdist[2],
		                 m_aCdist[3],
		                 m_aCdist[4]);

		// Rotation matrix (row-major)
		m_mRot = (Mat_<float>(3, 3) << m_aCr[0], m_aCr[1], m_aCr[2],
		          m_aCr[3], m_aCr[4], m_aCr[5],
		          m_aCr[6], m_aCr[7], m_aCr[8]);

		// Convert rotation matrix to Rodrigues vector
		Rodrigues(m_mRot, m_mvR);

		// Translation vector
		m_mvT = (Mat_<float>(3, 1) << m_aCt[0],
				 m_aCt[1],
				 m_aCt[2]);

		pthread_mutex_unlock(&m_mtxMat);
	}

	bool w_LCAlign::lidarToCamera(const Vector2i &vSizeImg, const Vector3f &vPi, Vector2i &vPo)
	{
		IF_F(m_mRot.empty());

		pthread_mutex_lock(&m_mtxMat);

		Mat image = (Mat_<float>(3, 1) << vPi.x(), vPi.y(), vPi.z());
		Mat mpCam = m_mRot * image + m_mvT;
		const double zCamera = mpCam.at<float>(2, 0);
		if (zCamera <= 1e-9)
		{
			pthread_mutex_unlock(&m_mtxMat);
			return false;
		}

		// Project
		vector<Point3f> vPlidar = {Point3f(vPi.x(), vPi.y(), vPi.z())};
		vector<Point2f> vPcam;
		projectPoints(vPlidar, m_mvR, m_mvT, m_mCam, m_mDistCoeffs, vPcam);

		pthread_mutex_unlock(&m_mtxMat);

		IF_F(vPcam.empty());

		Point2f pCam = vPcam[0];
		int px = std::round(pCam.x);
		int py = std::round(pCam.y);
		IF_F(px < 0 || px >= vSizeImg.x());
		IF_F(py < 0 || py >= vSizeImg.y());

		vPo = Vector2i(px, py);
		return true;
	}

	Vector2d w_LCAlign::getCamFocal(void)
	{
		return m_vCf;
	}

	Vector2d w_LCAlign::getCamCenter(void)
	{
		return m_vCc;
	}

	std::array<double, 5> w_LCAlign::getCamDistortion(void)
	{
		return m_aCdist;
	}

	std::array<double, 9> w_LCAlign::getCamR(void)
	{
		return m_aCr;
	}

	std::array<double, 3> w_LCAlign::getCamT(void)
	{
		return m_aCt;
	}

	void w_LCAlign::getCamT(const std::array<double, 3> &aT)
	{
		m_aCt = aT;
	}

	void w_LCAlign::setCamFocal(const Vector2d &vF)
	{
		m_vCf = vF;
	}

	void w_LCAlign::setCamCenter(const Vector2d &vC)
	{
		m_vCc = vC;
	}

	void w_LCAlign::setCamDistortion(const std::array<double, 5> &aD)
	{
		m_aCdist = aD;
	}

	void w_LCAlign::setCamR(const std::array<double, 9> &aR)
	{
		m_aCr = aR;
	}

	void w_LCAlign::updateCalib(void)
	{
		IF_(!check());

		Mat mIn;
		m_pRGBin->get(mIn);
		IF_(mIn.empty());
		IF_(mIn.channels() != 3);

		m_vCsize = Vector2i(mIn.cols, mIn.rows);
		vector<GEOMETRY_POINT> input;
		const uint64_t tStamp = m_pPCLin->get(input, 0);
		IF_(tStamp == 0);
		vector<GEOMETRY_POINT> output;
		output.reserve(input.size());

		const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
		for (const GEOMETRY_POINT &point : input)
		{
			Vector3f vP = point.m_vP;

			Vector2i vPimg = Vector2i::Zero();
			IF_CONT(!lidarToCamera(m_vCsize, vP, vPimg));

			Vec3b vCol = mIn.at<Vec3b>(vPimg.y(), vPimg.x());
			Vector3f vC(vCol[2], vCol[1], vCol[0]);
			vC *= 1.0 / 255.0;

			GEOMETRY_POINT colored = point;
			colored.m_vP = pose * vP;
			colored.m_vC = vC;
			output.push_back(colored);
		}

		m_pPCLout->set(output, tStamp);
	}

	void w_LCAlign::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateCalib();
		}
	}

}
