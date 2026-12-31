// w_NavBase.cpp
// Created on: May 29, 2018
// Author: yankai

#include "w_NavBase.h"

namespace kai
{

	w_NavBase::w_NavBase()
	{
	}

	w_NavBase::~w_NavBase()
	{
	}

	bool w_NavBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "tConfidenceTimeoutNs", m_tConfidenceTimeoutNs);

		return true;
	}

	bool w_NavBase::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		return true;
	}

	bool w_NavBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["tConfidenceTimeoutNs"] = m_tConfidenceTimeoutNs;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	void w_NavBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_ModuleBase::console(pConsole);

		w_Console *pC = static_cast<w_Console *>(pConsole);
		pC->addMsg("confidence=" + f2str(confidence()));
	}

	float w_NavBase::confidence(void)
	{
		std::lock_guard<std::mutex> lock(m_mtxConfidence);
		if (m_tConfidenceTimeoutNs &&
			getTns() - m_tConfidenceUpdatedNs >= m_tConfidenceTimeoutNs)
		{
			return 0.0f;
		}
		return m_confidence;
	}

	void w_NavBase::setConfidence(float confidence)
	{
		std::lock_guard<std::mutex> lock(m_mtxConfidence);
		m_confidence = std::isfinite(confidence) ? std::clamp(confidence, 0.0f, 100.0f) : 0.0f;
		m_tConfidenceUpdatedNs = getTns();
	}

}
