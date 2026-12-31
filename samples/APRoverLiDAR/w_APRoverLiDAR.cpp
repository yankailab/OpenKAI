#include "w_APRoverLiDAR.h"

#include <cmath>

namespace kai
{
	namespace
	{
		float headingDelta(float target, float heading)
		{
			return std::remainder(target - heading, 360.0f);
		}
	}

	w_APRoverLiDAR::w_APRoverLiDAR()
	{
	}

	w_APRoverLiDAR::~w_APRoverLiDAR()
	{
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_APRoverLiDAR::loadConfig(void)
	{
		IF_F(!this->w_APMavMove::loadConfig());
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		const json &config = *m_pJ;

		jKv(config, "steer", m_steer);
		jKv(config, "speed", m_speed);
		jKv(config, "pwmM", m_pwmM);
		jKv(config, "pwmD", m_pwmD);
		jKv(config, "iRCSteer", m_iRCSteer);
		jKv(config, "iRCThrottle", m_iRCThrottle);

		jKv(config, "tOutBtn", m_tOutBtn);
		jKv(config, "apModeMove", m_apModeMove);
		jKv(config, "octGridOccu", m_octGridOccu);
		jKv(config, "speedGo", m_speedGo);
		jKv(config, "steerTurn", m_steerTurn);
		jKv(config, "bumperTurnDeg", m_bumperTurnDeg);
		jKv(config, "hdgToleranceDeg", m_hdgToleranceDeg);
		jKv(config, "tOutNav", m_tOutNav);

		jKv(config, "iRCServo", m_iRCServo);
		jKv(config, "pwmServoON", m_pwmServoON);
		jKv(config, "pwmServoOFF", m_pwmServoOFF);
		jKv(config, "bEmergencyActiveLow", m_bEmergencyActiveLow);
		jKv(config, "bBumperActiveLow", m_bBumperActiveLow);

		IF_Le_F(!std::isfinite(m_speedGo) || m_speedGo <= 0 || m_speedGo > 1 ||
		            !std::isfinite(m_steerTurn) || m_steerTurn <= 0 || m_steerTurn > 1,
		        "speedGo and steerTurn must be in (0, 1]");
		IF_Le_F(!std::isfinite(m_bumperTurnDeg) || std::fabs(m_bumperTurnDeg) > 180 ||
		            !std::isfinite(m_hdgToleranceDeg) || m_hdgToleranceDeg <= 0 ||
		            m_hdgToleranceDeg >= 90,
		        "Invalid bumper heading offset or heading tolerance");
		IF_Le_F(!m_tOutBtn || !m_tOutNav || !std::isfinite(m_octGridOccu) || m_octGridOccu < 0,
		        "Invalid control timeout or occupancy threshold");
		stopControl(true);
		return true;
	}

	bool w_APRoverLiDAR::saveConfig(bool bExport)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		IF_F(!w_APMavMove::saveConfig(false));

		json &config = *m_pJ;
		config["steer"] = m_steer;
		config["speed"] = m_speed;
		config["pwmM"] = m_pwmM;
		config["pwmD"] = m_pwmD;
		config["iRCSteer"] = m_iRCSteer;
		config["iRCThrottle"] = m_iRCThrottle;
		config["tOutBtn"] = m_tOutBtn;
		config["apModeMove"] = m_apModeMove;
		config["octGridOccu"] = m_octGridOccu;
		config["speedGo"] = m_speedGo;
		config["steerTurn"] = m_steerTurn;
		config["bumperTurnDeg"] = m_bumperTurnDeg;
		config["hdgToleranceDeg"] = m_hdgToleranceDeg;
		config["tOutNav"] = m_tOutNav;
		config["iRCServo"] = m_iRCServo;
		config["pwmServoON"] = m_pwmServoON;
		config["pwmServoOFF"] = m_pwmServoOFF;
		config["bEmergencyActiveLow"] = m_bEmergencyActiveLow;
		config["bBumperActiveLow"] = m_bBumperActiveLow;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APRoverLiDAR::link(InstanceMgr *pM)
	{
		IF_F(!this->w_APMavMove::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		instanceName = "";
		jKv(config, "w_OctreeGridPCL", instanceName);
		m_pOctGrid =
		    dynamic_cast<w_OctreeGridPCL *>(static_cast<Base *>(pM->findModule(instanceName)));
		IF_Le_F(!m_pOctGrid, "w_OctreeGridPCL not found: " + instanceName);

		instanceName = "";
		jKv(config, "w_GeoFence", instanceName);
		m_pGfence = static_cast<w_GeoFence *>(pM->findModule(instanceName));
		IF_Le_F(!m_pGfence, "w_GeoFence not found: " + instanceName);

		return true;
	}

	bool w_APRoverLiDAR::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	void w_APRoverLiDAR::stop(void)
	{
		// Finish the worker's neutral/cutter-off output before linked modules are destroyed.
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_APRoverLiDAR::check(void)
	{
		NULL_F(m_pOctGrid);
		NULL_F(m_pGfence);

		return this->w_APMavMove::check();
	}

	void w_APRoverLiDAR::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}
			{
				std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
				if (updateCtrl())
				{
					updateDrive();
				}
			}
			OPENKAI_ON_PAUSE;
		}
		onPause();
	}

	void w_APRoverLiDAR::console(void *pConsole)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		NULL_(pConsole);
		this->w_APMavMove::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("steer = " + f2str(m_steer) + ", speed = " + f2str(m_speed));
		pC->addMsg("btnPressed = " + i2str(m_btnPressed));
		pC->addMsg("dMode = " + i2str(m_dMode));
		pC->addMsg("bServoON = " + i2str(m_bServoON));
		pC->addMsg("emergency = " + i2str(m_bEmergencyBtn) + ", bumper = " + i2str(m_bBumper));
		if (m_tButtonState)
		{
			pC->addMsg("BUTTON_CHANGE state = " + i2str(m_buttonState) +
			           ", age ms = " + std::to_string((getTns() - m_tButtonState) / 1000000));
		}
		pC->addMsg("bumperState = " + i2str(m_bumperState));
	}

	void w_APRoverLiDAR::jsonCmd(const json &request, void *pJSONBase)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);
		string cmd;
		IF_(!jKv(request, "cmd", cmd));

		updateButton();
		if (m_bEmergencyBtn)
		{
			stopControl(true);
		}

		bool bSuccess = false;
		string error;
		if (cmd == "setSteerSpeed")
		{
			const json *steer = jK(request, "steer");
			const json *speed = jK(request, "speed");
			bSuccess =
			    !m_bEmergencyBtn && steer && speed && steer->is_number() && speed->is_number();
			if (bSuccess)
			{
				const float steerValue = steer->get<float>();
				const float speedValue = speed->get<float>();
				bSuccess = std::isfinite(steerValue) && std::isfinite(speedValue);
				if (bSuccess)
				{
					resetAvoidance();
					m_dMode = apLiDAR_modeManual;
					m_btnPressed = apLiDAR_btnNone;
					m_bDirectControl = true;
					m_directSteer = steerValue;
					m_directSpeed = speedValue;
					m_tLastBtn = getTns();
					setSteerSpeed(steerValue, speedValue);
				}
			}
		}
		else if (cmd == "ctrlBtn")
		{
			string btn;
			jKv(request, "btn", btn);
			AP_LIDAR_BTN pressed = apLiDAR_btnNone;
			if (btn == "F")
			{
				pressed = apLiDAR_btnForward;
			}
			else if (btn == "L")
			{
				pressed = apLiDAR_btnLeft;
			}
			else if (btn == "R")
			{
				pressed = apLiDAR_btnRight;
			}
			else if (btn == "B")
			{
				pressed = apLiDAR_btnBackward;
			}
			else if (btn == "S")
			{
				pressed = apLiDAR_btnStop;
			}

			bSuccess =
			    pressed != apLiDAR_btnNone && (!m_bEmergencyBtn || pressed == apLiDAR_btnStop);
			if (bSuccess)
			{
				if (pressed == apLiDAR_btnStop)
				{
					stopControl(false); // STOP is latched immediately, even between control ticks.
				}
				else
				{
					resetAvoidance();
					m_dMode = apLiDAR_modeManual;
					m_bDirectControl = false;
					m_btnPressed = pressed;
					m_tLastBtn = getTns();
				}
			}
		}
		else if (cmd == "startAuto")
		{
			Vector4d position;
			bSuccess = !m_bEmergencyBtn && m_pGfence && getNavigation(position);
			if (bSuccess)
			{
				m_pGfence->setPosHdg(Vector2d(position.x(), position.y()), position.w());
				bSuccess = m_pGfence->getStatus().m_bValid;
			}
			if (bSuccess)
			{
				resetAvoidance();
				m_btnPressed = apLiDAR_btnNone;
				m_bDirectControl = false;
				m_dMode = apLiDAR_modeAuto;
			}
			else
			{
				stopControl(true);
				error = "Auto requires a valid polygon fence and fresh position/heading telemetry";
			}
		}
		else if (cmd == "setServo")
		{
			const json *servoON = jK(request, "bServoON");
			bSuccess = servoON && (servoON->is_boolean() ||
				(servoON->is_number_integer() && (*servoON == 0 || *servoON == 1)));
			if (bSuccess)
			{
				const bool on = servoON->is_boolean() ? servoON->get<bool>() : *servoON == 1;
				bSuccess = !on || !m_bEmergencyBtn;
				if (bSuccess)
				{
					m_bServoON = on;
				}
			}
		}
		else
		{
			return;
		}

		if (!bSuccess && m_bEmergencyBtn)
		{
			error = "Emergency button is pressed (BUTTON_CHANGE.state=" + i2str(m_buttonState) +
			        ", bit 0 active=" + (m_bEmergencyActiveLow ? "LOW" : "HIGH") +
			        ", age=" + std::to_string((getTns() - m_tButtonState) / 1000000) + " ms)";
		}
		NULL_(pJb);
		json jr = {{"cmd", cmd}, {"bSuccess", bSuccess}};
		if (!error.empty())
		{
			jr["error"] = error;
		}
		pJb->sendJson(jr);
	}

	void w_APRoverLiDAR::setSteerSpeed(float steer, float spd)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		m_steer = std::isfinite(steer) ? constrain(steer, -1.0f, 1.0f) : 0;
		m_speed = std::isfinite(spd) ? constrain(spd, -1.0f, 1.0f) : 0;
	}

	void w_APRoverLiDAR::onPause(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		stopControl(true);
		// Keep neutral/cutter-off overrides while paused; resume requires a new command.
		if (w_APMavMove::check())
		{
			updateDrive();
		}
	}

	void w_APRoverLiDAR::updateButton(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		NULL_(m_pAP);
		auto *pMavStreamin = m_pAP->getMavlinkStream();
		NULL_(pMavStreamin);
		mavlink_button_change_t msg{};
		uint64_t timestamp = 0;
		if (pMavStreamin->snapshot<MavButtonChange>(msg, timestamp))
		{
			const bool emergencyWasPressed = m_bEmergencyBtn;
			// ArduPilot reports raw pin levels, including pull-ups, not logical presses.
			m_bEmergencyBtn = ((msg.state & (1u << 0)) != 0) != m_bEmergencyActiveLow;
			m_bBumper = ((msg.state & (1u << 1)) != 0) != m_bBumperActiveLow;
			if (!m_tButtonState || m_buttonState != msg.state)
			{
				LOG_I("BUTTON_CHANGE state=" + i2str(msg.state) +
				      ", emergency=" + i2str(m_bEmergencyBtn) + ", bumper=" + i2str(m_bBumper));
			}
			m_buttonState = msg.state;
			m_tButtonState = timestamp;
			if (emergencyWasPressed && !m_bEmergencyBtn)
			{
				// Return to manual without restoring old movement or cutter commands.
				stopControl(true);
				m_dMode = apLiDAR_modeManual;
			}
		}
	}

	bool w_APRoverLiDAR::updateCtrl(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		if (!check())
		{
			stopControl(true);
			return false;
		}

		updateButton();
		if (m_bEmergencyBtn)
		{
			stopControl(true);
			return true;
		}

		const bool manualCommand = m_btnPressed != apLiDAR_btnNone || m_bDirectControl;
		if (m_dMode == apLiDAR_modeManual && manualCommand && getTns() - m_tLastBtn > m_tOutBtn)
		{
			stopControl(false);
		}

		Vector4d position;
		const bool navigationValid = getNavigation(position);
		if (navigationValid)
		{
			m_pGfence->setPosHdg(Vector2d(position.x(), position.y()), position.w());
		}

		if (m_dMode == apLiDAR_modeStandby)
		{
			setSteerSpeed(0, 0);
			return true;
		}
		const auto fence = m_pGfence->getStatus();
		if (m_dMode == apLiDAR_modeAuto && (!navigationValid || !fence.m_bValid))
		{
			stopControl(true);
			return true;
		}

		// Compare ArduRover custom modes, not the framework's AP_MODE enum.
		if (m_pAP->getCustomMode() != m_apModeMove)
		{
			m_pAP->setCustomMode(m_apModeMove);
			setSteerSpeed(0, 0);
			return true;
		}
		// Releasing the emergency button restores manual mode; a new command arms it.
		if (m_dMode == apLiDAR_modeManual && !manualCommand)
		{
			setSteerSpeed(0, 0);
			return true;
		}
		m_pAP->setArm(apArm_arm);
		if (m_pAP->getArm() != apArm_arm)
		{
			setSteerSpeed(0, 0);
			return true;
		}

		if (m_dMode == apLiDAR_modeManual)
		{
			resetAvoidance();
			if (m_btnPressed == apLiDAR_btnForward)
			{
				setSteerSpeed(0, m_speedGo);
			}
			else if (m_btnPressed == apLiDAR_btnBackward)
			{
				setSteerSpeed(0, -m_speedGo);
			}
			else if (m_btnPressed == apLiDAR_btnLeft)
			{
				setSteerSpeed(-m_steerTurn, 0);
			}
			else if (m_btnPressed == apLiDAR_btnRight)
			{
				setSteerSpeed(m_steerTurn, 0);
			}
			else if (m_bDirectControl)
			{
				setSteerSpeed(m_directSteer, m_directSpeed);
			}
			else
			{
				setSteerSpeed(0, 0);
			}
		}
		else if (m_dMode == apLiDAR_modeAuto)
		{
			updateAuto(position.w(), fence);
		}
		return true;
	}

	void w_APRoverLiDAR::updateDrive(void)
	{
		std::lock_guard<std::recursive_mutex> lock(m_ctrlMutex);
		setRCChan(m_iRCServo, m_bServoON ? m_pwmServoON : m_pwmServoOFF, false);
		setRCChan(m_iRCSteer,
		          constrain(m_steer * m_pwmD + m_pwmM, m_pwmM - m_pwmD, m_pwmM + m_pwmD), false);
		setRCChan(m_iRCThrottle,
		          constrain(m_speed * m_pwmD + m_pwmM, m_pwmM - m_pwmD, m_pwmM + m_pwmD),
		          true); // flash cmd to AP mavlink
	}

	bool w_APRoverLiDAR::getNavigation(Vector4d &position)
	{
		NULL_F(m_pAP);
		auto *pMavStreamin = m_pAP->getMavlinkStream();
		NULL_F(pMavStreamin);
		mavlink_global_position_int_t msg{};
		uint64_t timestamp = 0;
		IF_F(!pMavStreamin->snapshot<MavGlobalPositionINT>(msg, timestamp));
		IF_F(getTns() - timestamp > m_tOutNav || msg.hdg >= 36000);
		// GLOBAL_POSITION_INT uses centidegrees; UINT16_MAX means unknown heading.
		position = Vector4d(msg.lat * 1e-7, msg.lon * 1e-7, msg.alt * 1e-3, msg.hdg * 1e-2);
		return true;
	}

	void w_APRoverLiDAR::resetAvoidance(void)
	{
		m_bumperState = bumperClear;
		m_bFenceTurning = false;
	}

	void w_APRoverLiDAR::stopControl(bool cutterOff)
	{
		m_dMode = apLiDAR_modeStandby;
		m_btnPressed = apLiDAR_btnNone;
		m_bDirectControl = false;
		resetAvoidance();
		setSteerSpeed(0, 0);
		if (cutterOff)
		{
			m_bServoON = false;
		}
	}

	void w_APRoverLiDAR::updateAuto(float heading, const GeoFenceStatus &fence)
	{
		// Contact takes priority over prediction: back away until the bumper releases.
		if (m_bBumper)
		{
			m_bumperState = bumperReverse;
			m_bFenceTurning = false;
			setSteerSpeed(0, -m_speedGo);
			return;
		}
		if (m_bumperState == bumperReverse)
		{
			m_bumperTargetHdg = heading + m_bumperTurnDeg;
			m_bumperState = bumperTurn;
		}
		if (m_bumperState == bumperTurn)
		{
			float remaining = headingDelta(m_bumperTargetHdg, heading);
			const float direction = m_bumperTurnDeg < 0 ? -1.0f : 1.0f;
			if (std::fabs(remaining) == 180.0f)
			{
				remaining = 180.0f * direction;
			}
			// Accept passing the target between samples as well as reaching its tolerance.
			if (std::fabs(remaining) > m_hdgToleranceDeg && remaining * direction > 0)
			{
				setSteerSpeed(direction * m_steerTurn, 0);
				return;
			}
			m_bumperState = bumperClear;
		}

		if (fence.m_bTurnRequired)
		{
			if (!m_bFenceTurning)
			{
				m_fenceTurnDir = fence.m_turnDeg < 0 ? -1.0f : 1.0f;
				m_bFenceTurning = true;
			}
			setSteerSpeed(m_fenceTurnDir * m_steerTurn, 0);
			return;
		}
		if (m_pOctGrid->bSelectedOccupied(m_octGridOccu))
		{
			// Keep a fence encounter's direction until both hazards clear, avoiding
			// a right obstacle turn that steers back into a left fence turn.
			setSteerSpeed((m_bFenceTurning ? m_fenceTurnDir : 1.0f) * m_steerTurn, 0);
		}
		else
		{
			m_bFenceTurning = false;
			setSteerSpeed(0, m_speedGo);
		}
	}

}
