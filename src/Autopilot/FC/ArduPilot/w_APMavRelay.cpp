#include "w_APMavRelay.h"

namespace kai
{

	w_APMavRelay::w_APMavRelay()
	{
	}

	w_APMavRelay::~w_APMavRelay()
	{
	}

	bool w_APMavRelay::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &j = *m_pJ;

		m_vRelay.clear();
		const json *pJc = jK(j, "channels");
		OPENKAI_RETURN_IF(!pJc || !pJc->is_object(), true);
		const json &jc = *pJc;

		for (auto it = jc.begin(); it != jc.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			APRelay s;
			s.m_configKey = it.key();
			s.init();
			jKv(jEntry, "iChan", s.m_iChan);
			jKv(jEntry, "bRelay", s.m_bRelay);
			m_vRelay.push_back(s);
		}

		return true;
	}

	bool w_APMavRelay::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		json &channels = j["channels"];
		if (!channels.is_object())
		{
			channels = json::object();
		}
		for (size_t i = 0; i < m_vRelay.size(); ++i)
		{
			APRelay &entry = m_vRelay[i];
			if (entry.m_configKey.empty())
			{
				entry.m_configKey = std::to_string(i);
				while (channels.contains(entry.m_configKey))
				{
					entry.m_configKey += "_";
				}
			}
			json &value = channels[entry.m_configKey];
			if (!value.is_object())
			{
				value = json::object();
			}
			value["iChan"] = entry.m_iChan;
			value["bRelay"] = entry.m_bRelay;
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavRelay::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &j = *m_pJ;

		string n = "";
		jKv(j, "w_APMavBase", n);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(n));
		NULL_F(m_pAP);

		return true;
	}

	bool w_APMavRelay::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavRelay::check(void)
	{
		NULL_F(m_pAP);
		NULL_F(m_pAP->getMavlinkStream());

		return this->w_ModuleBase::check();
	}

	void w_APMavRelay::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateRelay();
		}
	}

	void w_APMavRelay::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);
		IF_(!check());

		for (APRelay s : m_vRelay)
		{
			(static_cast<w_Console *>(pConsole))
			    ->addMsg("Chan:" + i2str(static_cast<int>(s.m_iChan)) +
			                 ", bRelay=" + i2str(static_cast<int>(s.m_bRelay)),
			             1);
		}
	}

	void w_APMavRelay::updateRelay(void)
	{
		IF_(!check());

		d_MavlinkStream *pMavout = m_pAP->getMavlinkStream();

		for (APRelay s : m_vRelay)
		{
			pMavout->clDoSetRelay(s.m_iChan, s.m_bRelay);
		}
	}

}
