#include "w_AutopilotBase.h"

namespace kai
{

	w_AutopilotBase::w_AutopilotBase()
	{
	}

	w_AutopilotBase::~w_AutopilotBase()
	{
	}

	bool w_AutopilotBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "type", m_type);

		return true;
	}

	bool w_AutopilotBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["type"] = m_type;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_AutopilotBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));

		return true;
	}

	bool w_AutopilotBase::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_AutopilotBase::check(void)
	{
		return this->w_ModuleBase::check();
	}

	void w_AutopilotBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("-State-", 1);
		const char *armMsg = "\tARM: unknown";
		switch (getArm())
		{
		case apArm_disarm:
			armMsg = "\tARM: disarmed";
			break;
		case apArm_arm:
			armMsg = "\tARM: armed";
			break;
		default:
			break;
		}
		pC->addMsg(armMsg, 1);

		pC->addMsg("-Mode-", 1);
		pC->addMsg("\tapMode:" + i2str(getMode()), 1);

		pC->addMsg("Global Pos-----------------------", 1);
		pC->addMsg(
		    "\tlat=\t" + lf2str(m_vPosGlobal.x(), 7) + "\tlon=\t" + lf2str(m_vPosGlobal.y(), 7), 1);
		pC->addMsg("\talt=\t" + lf2str(m_vPosGlobal.z(), 2) + "\trelAlt=\t" + lf2str(m_rAlt, 2), 1);
		pC->addMsg("\thdg=\t" + lf2str(m_vPosGlobal.w(), 2), 1);

		pC->addMsg("-Home Pos-", 1);
		pC->addMsg("\tlat=\t" + f2str(m_vPosHome.x(), 7) + "\tlon=\t" + f2str(m_vPosHome.y(), 7) +
		               "\talt=\t" + f2str(m_vPosHome.z(), 7),
		           1);

		pC->addMsg("-Velocity-", 1);
		pC->addMsg("\tvx=\t" + f2str(m_vVelocity.x()) +
		               "\tvy=\t" + f2str(m_vVelocity.y()) +
		               "\tvz=\t" + f2str(m_vVelocity.z()),
		           1);

		pC->addMsg("-Battery-", 1);
		pC->addMsg("\tbatt=\t" + f2str(m_battery));
	}

	void w_AutopilotBase::jsonCmd(const json &request, void *pJSONBase)
	{
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);
		string cmd;
		IF_(!jKv(request, "cmd", cmd));
	}

	AP_TYPE w_AutopilotBase::getType(void)
	{
		return m_type;
	}

	bool w_AutopilotBase::setMode(AP_MODE mode)
	{
		m_mode = mode;
		return true;
	}

	bool w_AutopilotBase::setArm(AP_ARM arm)
	{
		m_arm = arm;
		return true;
	}

	AP_MODE w_AutopilotBase::getMode(void)
	{
		return apMode_unknown;
	}

	AP_ARM w_AutopilotBase::getArm(void)
	{
		return apArm_unknown;
	}

	float w_AutopilotBase::getRelativeAlt(void)
	{
		return m_rAlt;
	}

	const Vector4d &w_AutopilotBase::getPosGlobal(void)
	{
		return m_vPosGlobal;
	}

	const Vector3f &w_AutopilotBase::getVelocity(void)
	{
		return m_vVelocity;
	}

	const Vector4d &w_AutopilotBase::getPosHome(void)
	{
		return m_vPosHome;
	}

	float w_AutopilotBase::getBattery(void)
	{
		return m_battery;
	}

	void w_AutopilotBase::updateAutopilot(void)
	{
		IF_(!check());
	}

	void w_AutopilotBase::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateAutopilot();
		}
	}

}
