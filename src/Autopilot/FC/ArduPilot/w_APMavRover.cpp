#include "w_APMavRover.h"

namespace kai
{

	w_APMavRover::w_APMavRover()
	{
	}

	w_APMavRover::~w_APMavRover()
	{
	}

	bool w_APMavRover::loadConfig(void)
	{
		IF_F(!this->w_APMavBase::loadConfig());

		return true;
	}

	bool w_APMavRover::saveConfig(bool bExport)
	{
		IF_F(!w_APMavBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavRover::link(InstanceMgr *pM)
	{
		IF_F(!this->w_APMavBase::link(pM));

		return true;
	}

	bool w_APMavRover::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavRover::check(void)
	{
		return this->w_APMavBase::check();
	}

	void w_APMavRover::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_APMavBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);

		pC->addMsg("-Custom Mode-", 1);
		pC->addMsg("\tcustom mode=\t" + i2str(getCustomMode()) + "\t" + getModeName(), 1);
	}

	void w_APMavRover::jsonCmd(const json &request, void *pJSONBase)
	{
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);
		string cmd;
		IF_(!jKv(request, "cmd", cmd));
	}

	string w_APMavRover::getModeName(void)
	{
		const uint8_t iModeR = m_customModeFC;
		if (iModeR >= kAPRoverCustomModes)
		{
			return "?";
		}
		if (iModeR < 0)
		{
			return "?";
		}

		return kAPRoverCustomModeName[iModeR];
	}

	void w_APMavRover::updateApMavSend(void)
	{
		this->w_APMavBase::updateApMavSend();

		IF_(!check());
	}

	void w_APMavRover::updateApMavRecv(void)
	{
		this->w_APMavBase::updateApMavRecv();

		IF_(!check());

		switch (m_customModeFC)
		{
		case AP_ROVER_GUIDED:
			m_modeFC = apMode_ok;
			break;

		case AP_ROVER_HOLD:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_LOITER:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_FOLLOW:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_AUTO:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_RTL:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_SMART_RTL:
			m_modeFC = apMode_fc;
			break;
		case AP_ROVER_INITIALISING:
			m_modeFC = apMode_fc;
			break;

		case AP_ROVER_MANUAL:
			m_modeFC = apMode_manual;
			break;
		case AP_ROVER_ACRO:
			m_modeFC = apMode_manual;
			break;
		case AP_ROVER_STEERING:
			m_modeFC = apMode_manual;
			break;

		default:
			m_modeFC = apMode_unknown;
			break;
		}
	}

	void w_APMavRover::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateApMavRecv();

			updateApMavSend();
		}
	}

}
