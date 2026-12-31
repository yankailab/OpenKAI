// w_PCRemove.cpp
// Created on: Sept 3, 2020
// Author: yankai

#include "w_PCRemove.h"

namespace kai
{

	w_PCRemove::w_PCRemove()
	{
	}

	w_PCRemove::~w_PCRemove()
	{
	}

	bool w_PCRemove::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "nP", m_nP);
		jKv(config, "r", m_r);

		return true;
	}

	bool w_PCRemove::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		return true;
	}

	bool w_PCRemove::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["nP"] = m_nP;
		config["r"] = m_r;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCRemove::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCRemove::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_PCRemove::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateFilter();
		}
	}

	void w_PCRemove::updateFilter(void)
	{
		IF_(!check());

		// TODO: remove outliers from point-cloud snapshots.
	}

}
