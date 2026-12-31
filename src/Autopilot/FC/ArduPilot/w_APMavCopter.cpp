#include "w_APMavCopter.h"

namespace kai
{

	w_APMavCopter::w_APMavCopter()
	{
	}

	w_APMavCopter::~w_APMavCopter()
	{
	}

	bool w_APMavCopter::loadConfig(void)
	{
		IF_F(!this->w_APMavBase::loadConfig());

		return true;
	}

	bool w_APMavCopter::saveConfig(bool bExport)
	{
		IF_F(!w_APMavBase::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavCopter::link(InstanceMgr *pM)
	{
		IF_F(!this->w_APMavBase::link(pM));

		return true;
	}

	bool w_APMavCopter::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavCopter::check(void)
	{
		return this->w_APMavBase::check();
	}

	void w_APMavCopter::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_APMavBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);

		pC->addMsg("-Custom Mode-", 1);
		pC->addMsg("\tcustom mode=\t" + i2str(getCustomMode()) + "\t" + getModeName(), 1);
	}

	void w_APMavCopter::jsonCmd(const json &request, void *pJSONBase)
	{
		w_JSONBase *pJb = static_cast<w_JSONBase *>(pJSONBase);
		string cmd;
		IF_(!jKv(request, "cmd", cmd));
	}

	string w_APMavCopter::getModeName(void)
	{
		const uint8_t iModeR = m_customModeFC;
		if (iModeR >= kAPCopterCustomModes)
		{
			return "?";
		}
		if (iModeR < 0)
		{
			return "?";
		}

		return kAPCopterCustomModeName[iModeR];
	}

	void w_APMavCopter::takeOff(float alt)
	{
		IF_(!check());

		m_pMavStreamin->clNavTakeoff(alt);
	}

	void w_APMavCopter::updateApMavSend(void)
	{
		this->w_APMavBase::updateApMavSend();

		IF_(!check());
	}

	void w_APMavCopter::updateApMavRecv(void)
	{
		this->w_APMavBase::updateApMavRecv();

		IF_(!check());

		switch (m_customModeFC)
		{
		case AP_COPTER_GUIDED:
			m_modeFC = apMode_ok;
			break;
		case AP_COPTER_GUIDED_NOGPS:
			m_modeFC = apMode_ok;
			break;

		case AP_COPTER_LOITER:
			m_modeFC = apMode_fc;
			break;
		case AP_COPTER_AUTO:
			m_modeFC = apMode_fc;
			break;
		case AP_COPTER_RTL:
			m_modeFC = apMode_fc;
			break;
		case AP_COPTER_LAND:
			m_modeFC = apMode_fc;
			break;

		case AP_COPTER_STABILIZE:
			m_modeFC = apMode_manual;
			break;
		case AP_COPTER_ACRO:
			m_modeFC = apMode_manual;
			break;
		case AP_COPTER_ALT_HOLD:
			m_modeFC = apMode_manual;
			break;

		default:
			m_modeFC = apMode_unknown;
			break;
		}
	}

	void w_APMavCopter::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateApMavRecv();

			updateApMavSend();
		}
	}

}
