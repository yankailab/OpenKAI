#include "w_APMavRcChannel.h"

namespace kai
{

	w_APMavRcChannel::w_APMavRcChannel()
	{
		m_rcMode.update();
		m_rcStickV.update();
		m_rcStickH.update();
	}

	w_APMavRcChannel::~w_APMavRcChannel()
	{
	}

	bool w_APMavRcChannel::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "iRCModeChan", m_rcMode.m_iChan);
		jKv<int>(j, "vRCModeDiv", m_rcMode.m_vDiv);
		jKv(j, "iRCStickV", m_rcStickV.m_iChan);
		jKv(j, "iRCStickH", m_rcStickH.m_iChan);

		jKv<int>(j, "vRCModeDiv", m_rcStickV.m_vDiv);
		jKv<int>(j, "vRCModeDiv", m_rcStickH.m_vDiv);

		m_rcMode.update();
		m_rcStickV.update();
		m_rcStickH.update();

		return true;
	}

	bool w_APMavRcChannel::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		j["iRCModeChan"] = m_rcMode.m_iChan;
		j["vRCModeDiv"] = m_rcMode.m_vDiv;
		j["iRCStickV"] = m_rcStickV.m_iChan;
		j["iRCStickH"] = m_rcStickH.m_iChan;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavRcChannel::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "w_APMavBase", n);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(n));
		NULL_F(m_pAP);

		return true;
	}

	bool w_APMavRcChannel::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavRcChannel::check(void)
	{
		NULL_F(m_pAP);
		NULL_F(m_pAP->getMavlinkStream());

		return this->w_ModuleBase::check();
	}

	void w_APMavRcChannel::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateRCChannel();
		}
	}

	void w_APMavRcChannel::console(void *pConsole)
	{
		NULL_(pConsole);
		IF_(!check());
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("iMode: " + i2str(m_rcMode.i()), 1);
		pC->addMsg("stickV = " + f2str(m_rcStickV.v()), 1);
		pC->addMsg("stickH = " + f2str(m_rcStickH.v()), 1);
	}

	void w_APMavRcChannel::updateRCChannel(void)
	{
		IF_(!check());

		uint16_t pwm;

		// pwm = m_pAP->getMavlinkStream()->get<MavRcChannels>()->getRC ( m_rcMode.m_iChan );
		// IF_ ( pwm == UINT16_MAX );
		// m_rcMode.pwm ( pwm );
		// int iMode = m_rcMode.i();

		pwm = m_pAP->getMavlinkStream()->get<MavRcChannels>()->getRC(m_rcStickV.m_iChan);
		IF_(pwm == UINT16_MAX);
		m_rcStickV.set(pwm);

		pwm = m_pAP->getMavlinkStream()->get<MavRcChannels>()->getRC(m_rcStickH.m_iChan);
		IF_(pwm == UINT16_MAX);
		m_rcStickH.set(pwm);
	}

}
