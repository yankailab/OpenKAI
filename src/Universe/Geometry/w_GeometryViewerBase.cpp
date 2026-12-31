// w_GeometryViewerBase.cpp
// Created on: May 28, 2020
// Author: yankai

#include "w_GeometryViewerBase.h"

namespace kai
{

	w_GeometryViewerBase::w_GeometryViewerBase()
	{
		m_vWinSize = Vector2i(1280, 720);
		m_vCoR = Vector3f(0, 0, 0);
	}

	w_GeometryViewerBase::~w_GeometryViewerBase()
	{
	}

	bool w_GeometryViewerBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv<int>(config, "vWinSize", m_vWinSize);
		jKv(config, "bFullScreen", m_bFullScreen);

		jKv(config, "camProjType", m_camProj.m_type);
		jKv(config, "camFov", m_camProj.m_fov);
		jKv<float>(config, "vCamLR", m_camProj.m_vLR);
		jKv<float>(config, "vCamBT", m_camProj.m_vBT);
		jKv<float>(config, "vCamNF", m_camProj.m_vNF);

		jKv<float>(config, "vCamLookAt", m_camPose.m_vLookAt);
		jKv<float>(config, "vCamEye", m_camPose.m_vEye);
		jKv<float>(config, "vCamUp", m_camPose.m_vUp);
		m_camPoseDefault = m_camPose;

		jKv<float>(config, "vCoR", m_vCoR);
		jKv(config, "dTexpire", m_dTexpire);

		jKv(config, "nPbuf", m_nPbuf);
		jKv(config, "nLbuf", m_nLbuf);

		IF_Le_F(m_nPbuf < 0 || m_nLbuf < 0, "Negative geometry rendering limit");

		return true;
	}

	bool w_GeometryViewerBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["vWinSize"] = {m_vWinSize.x(), m_vWinSize.y()};
		config["bFullScreen"] = m_bFullScreen;
		config["camProjType"] = m_camProj.m_type;
		config["camFov"] = m_camProj.m_fov;
		config["vCamLR"] = {m_camProj.m_vLR.x(), m_camProj.m_vLR.y()};
		config["vCamBT"] = {m_camProj.m_vBT.x(), m_camProj.m_vBT.y()};
		config["vCamNF"] = {m_camProj.m_vNF.x(), m_camProj.m_vNF.y()};
		config["vCamLookAt"] = {m_camPose.m_vLookAt.x(), m_camPose.m_vLookAt.y(),
		                        m_camPose.m_vLookAt.z()};
		config["vCamEye"] = {m_camPose.m_vEye.x(), m_camPose.m_vEye.y(), m_camPose.m_vEye.z()};
		config["vCamUp"] = {m_camPose.m_vUp.x(), m_camPose.m_vUp.y(), m_camPose.m_vUp.z()};
		config["vCoR"] = {m_vCoR.x(), m_vCoR.y(), m_vCoR.z()};
		config["dTexpire"] = m_dTexpire;
		config["nPbuf"] = m_nPbuf;
		config["nLbuf"] = m_nLbuf;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_GeometryViewerBase::start(void)
	{
		NULL_F(m_pT);
		IF_F(!m_pT->startThread(getUpdate, this));

		return true;
	}

	bool w_GeometryViewerBase::check(void)
	{
		return this->w_ModuleBase::check();
	}

	void w_GeometryViewerBase::resetCamPose(void)
	{
		m_camPose = m_camPoseDefault;
	}

	void w_GeometryViewerBase::setCamPose(const GVIEWER_CAM_POSE &camPose)
	{
		m_camPose = camPose;
		updateCamPose();
	}

	GVIEWER_CAM_POSE w_GeometryViewerBase::getCamPose(void)
	{
		return m_camPose;
	}

	void w_GeometryViewerBase::setCamProj(const GVIEWER_CAM_PROJ &camProj)
	{
		m_camProj = camProj;
		updateCamProj();
	}

	GVIEWER_CAM_PROJ w_GeometryViewerBase::getCamProj(void)
	{
		return m_camProj;
	}

	void w_GeometryViewerBase::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateAllGeometries();

			// override this method in inherited class
			// update front end in the inherited class
		}
	}

	void w_GeometryViewerBase::updateAllGeometries(void)
	{
		// Concrete viewers own and collect their typed sources.
	}

	void w_GeometryViewerBase::updateCamProj(void)
	{
		IF_(!check());

		// override this method in inherited class
		// update camera projection parameters by m_camProj
	}

	void w_GeometryViewerBase::updateCamPose(void)
	{
		IF_(!check());

		// override this method in inherited class
		// update camera pose parameters by m_camProj
	}

}
