#include "w_APMavVisionEstimate.h"

#include <cmath>

namespace kai
{

	w_APMavVisionEstimate::w_APMavVisionEstimate()
	{
		m_mTsensor2aero = Eigen::Matrix4f{
		    {0, 0, -1, 0},
								   {1, 0, 0, 0},
								   {0, -1, 0, 0},
								   {0, 0, 0, 1}}; // default for T265
		m_mTaero2sensor = m_mTsensor2aero.inverse();

		m_vAxisRPY = Vector3i(0, 1, 2);

		m_dSpd.x = 0;
		m_dSpd.y = 0;
		m_dSpd.z = 0;
	}

	w_APMavVisionEstimate::~w_APMavVisionEstimate()
	{
	}

	bool w_APMavVisionEstimate::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "bPos", m_bPos);
		jKv(config, "bSpd", m_bSpd);
		jKv(config, "thrJumpPos", m_thrJumpPos);
		jKv(config, "thrJumpSpd", m_thrJumpSpd);
		jKv<int>(config, "vAxisRPY", m_vAxisRPY);
		jKv(config, "apModeInError", m_apModeInError);

		vector<float> vT;
		jKv<float>(config, "mTsensor2aero", vT);
		if (vT.size() == 16)
		{
			m_mTsensor2aero = Eigen::Matrix4f{{vT[0], vT[1], vT[2], vT[3]},
			                                  {vT[4], vT[5], vT[6], vT[7]},
			                                  {vT[8], vT[9], vT[10], vT[11]},
			                                  {vT[12], vT[13], vT[14], vT[15]}};
			m_mTaero2sensor = m_mTsensor2aero.inverse();
		}

		return true;
	}

	bool w_APMavVisionEstimate::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["bPos"] = m_bPos;
		config["bSpd"] = m_bSpd;
		config["thrJumpPos"] = m_thrJumpPos;
		config["thrJumpSpd"] = m_thrJumpSpd;
		config["apModeInError"] = m_apModeInError;
		config["vAxisRPY"] = {m_vAxisRPY[0], m_vAxisRPY[1], m_vAxisRPY[2]};
		json values = json::array();
		for (int row = 0; row < 4; ++row)
		{
			for (int col = 0; col < 4; ++col)
			{
				values.push_back(m_mTsensor2aero(row, col));
			}
		}
		config["mTsensor2aero"] = values;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavVisionEstimate::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		instanceName = "";
		jKv(config, "w_APMavBase", instanceName);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(instanceName));
		NULL_F(m_pAP);

		instanceName = "";
		jKv(config, "w_NavBase", instanceName);
		m_pNav = static_cast<w_NavBase *>(pM->findModule(instanceName));
		NULL_F(m_pNav);

		return true;
	}

	bool w_APMavVisionEstimate::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavVisionEstimate::check(void)
	{
		NULL_F(m_pAP);
		NULL_F(m_pAP->getMavlinkStream());
		NULL_F(m_pNav);

		return this->w_ModuleBase::check();
	}

	void w_APMavVisionEstimate::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			if (!updateVisionEstimate())
			{
				if (m_apModeInError >= 0)
				{
					// int apMode = m_pAP->getMode();
					// if ((apMode == AP_COPTER_AUTO) ||
					// 	(apMode == AP_COPTER_LOITER) ||
					// 	(apMode == AP_COPTER_GUIDED))
					// {
					// 	m_pAP->setMode(m_apModeInError);
					// }
				}
			}
		}
	}

	void w_APMavVisionEstimate::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		string msg;
		msg = "vPos = (" + f2str(m_dPos.x, 3) + ", " + f2str(m_dPos.y, 3) + ", " +
		      f2str(m_dPos.z, 3) + ")";
		pC->addMsg(msg, 1);

		msg = "vYPR = (" + f2str(m_dPos.roll, 3) + ", " + f2str(m_dPos.pitch, 3) + ", " +
		      f2str(m_dPos.yaw, 3) + ")";
		pC->addMsg(msg, 1);

		msg = "vSpd = (" + f2str(m_dSpd.x, 3) + ", " + f2str(m_dSpd.y, 3) + ", " +
		      f2str(m_dSpd.z, 3) + ")";
		pC->addMsg(msg, 1);

		msg = "iReset = " + i2str(m_iReset);
		pC->addMsg(msg, 1);

		msg = "bNaN = " + i2str(m_bNaN);
		pC->addMsg(msg, 1);
	}

	void w_APMavVisionEstimate::sendPosEstimate(void)
	{
		// Eigen::Matrix4f mTsensorPoseSensorRef = m_pNav->mT();
		// Eigen::Matrix4f mTaeroPoseAeroRef = m_mTsensor2aero
		//     * (mTsensorPoseSensorRef * m_mTaero2sensor);
		// Eigen::Matrix3f mRot = mTaeroPoseAeroRef.block(0, 0, 3, 3);
		// // Eigen 5 returns canonical angle ranges for the configured axis order.
		// Vector3f vRPY = mRot.canonicalEulerAngles(
		// 	m_vAxisRPY.x(), m_vAxisRPY.y(), m_vAxisRPY.z());

		// float vCov[21] = {m_covPose, 0, 0, 0, 0, 0,
		// 				  m_covPose, 0, 0, 0, 0,
		// 				  m_covPose, 0, 0, 0,
		// 				  m_covTwist, 0, 0,
		// 				  m_covTwist, 0,
		// 				  m_covTwist};

		// m_dPos.x = mTaeroPoseAeroRef(0, 3);
		// m_dPos.y = mTaeroPoseAeroRef(1, 3);
		// m_dPos.z = mTaeroPoseAeroRef(2, 3);
		// m_dPos.roll = vRPY(0);
		// m_dPos.pitch = vRPY(1);
		// m_dPos.yaw = vRPY(2);
		// memcpy(m_dPos.covariance, vCov, sizeof(float) * 21);
		// m_dPos.reset_counter = m_iReset;
		// m_pAP->getMavlinkStream()->add<MavVisionPositionEstimate>(m_dPos);
	}

	void w_APMavVisionEstimate::sendSpeedEstimate(void)
	{
		// Vector3f vV = m_pNav->v();
		// Eigen::Matrix4f V_aeroRef_aeroBody;
		// V_aeroRef_aeroBody.block(0, 0, 3, 3) = Eigen::Quaternionf(1, 0, 0, 0).toRotationMatrix();
		// V_aeroRef_aeroBody(0, 3) = vV.x();
		// V_aeroRef_aeroBody(1, 3) = vV.y();
		// V_aeroRef_aeroBody(2, 3) = vV.z();
		// V_aeroRef_aeroBody = m_mTsensor2aero * V_aeroRef_aeroBody;

		// float vCov2[9] = {m_covPose, 0, 0,
		// 				  0, m_covPose, 0,
		// 				  0, 0, m_covPose};

		// m_dSpd.x = V_aeroRef_aeroBody(0, 3);
		// m_dSpd.y = V_aeroRef_aeroBody(1, 3);
		// m_dSpd.z = V_aeroRef_aeroBody(2, 3);
		// memcpy(m_dSpd.covariance, vCov2, sizeof(float) * 9);
		// m_dPos.reset_counter = m_iReset;
		// m_pAP->getMavlinkStream()->add<MavVisionSpeedEstimate>(m_dSpd);
	}

	void w_APMavVisionEstimate::updateResetCounter(void)
	{
		// Vector3f vT = m_pNav->t();
		// Vector3f vV = m_pNav->v();

		// Vector3f dvT = vT - m_vTprev;
		// Vector3f dvV = vV - m_vVprev;
		// m_vTprev = vT;
		// m_vVprev = vV;

		// float dT = dvT.norm();
		// float dV = dvV.norm();

		// IF_((dT < m_thrJumpPos) && (dV < m_thrJumpSpd));

		// m_iReset++;
		// if (m_iReset > 255)
		// 	m_iReset = 1;
	}

	bool w_APMavVisionEstimate::bNaN(void)
	{
		IF_F(!check());

		// Vector3f v = m_pNav->t();
		// OPENKAI_RETURN_IF(isnan(v.x()), true);
		// OPENKAI_RETURN_IF(isnan(v.y()), true);
		// OPENKAI_RETURN_IF(isnan(v.z()), true);

		// v = m_pNav->v();
		// OPENKAI_RETURN_IF(isnan(v.x()), true);
		// OPENKAI_RETURN_IF(isnan(v.y()), true);
		// OPENKAI_RETURN_IF(isnan(v.z()), true);

		return false;
	}

	bool w_APMavVisionEstimate::updateVisionEstimate(void)
	{
		IF_F(!check());

		m_bNaN = bNaN();
		IF_F(m_bNaN);

		// IF_F(m_pNav->bError());

		m_conf = m_pNav->confidence();
		m_covPose = m_linearAccelCov * std::pow(10, 3 - static_cast<int>(m_conf));
		m_covTwist = m_angularVelCov * std::pow(10, 1 - static_cast<int>(m_conf));
		updateResetCounter();

		if (m_bPos)
		{
			sendPosEstimate();
		}

		if (m_bSpd)
		{
			sendSpeedEstimate();
		}

		return true;
	}

}
