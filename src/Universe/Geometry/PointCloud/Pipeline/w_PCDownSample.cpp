// w_PCDownSample.cpp
// Created on: Feb 7, 2021
// Author: yankai

#include "w_PCDownSample.h"

namespace kai
{

	w_PCDownSample::w_PCDownSample()
	{
	}

	w_PCDownSample::~w_PCDownSample()
	{
	}

	bool w_PCDownSample::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "rVoxel", m_rVoxel);

		return true;
	}

	bool w_PCDownSample::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		return true;
	}

	bool w_PCDownSample::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["rVoxel"] = m_rVoxel;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCDownSample::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCDownSample::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_PCDownSample::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateFilter();
		}
	}

	void w_PCDownSample::updateFilter(void)
	{
		IF_(!check());

		// TODO: downsample point-cloud snapshots using m_rVoxel.
	}

}
