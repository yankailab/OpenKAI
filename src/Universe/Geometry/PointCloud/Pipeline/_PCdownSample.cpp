/*
 * _PCdownSample.cpp
 *
 *  Created on: Feb 7, 2021
 *      Author: yankai
 */

#include "_PCdownSample.h"

namespace kai
{

	_PCdownSample::_PCdownSample()
	{
	}

	_PCdownSample::~_PCdownSample()
	{
	}

	bool _PCdownSample::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "rVoxel", m_rVoxel);

		return true;
	}

	bool _PCdownSample::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "_TransformRigid", tfName);
		m_pTf = dynamic_cast<_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "_TransformRigid not found: " + tfName);

		return true;
	}

	bool _PCdownSample::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &j = *m_pJ;
		j["rVoxel"] = m_rVoxel;

		IF__(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool _PCdownSample::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool _PCdownSample::check(void)
	{
		return w_ModuleBase::check();
	}

	void _PCdownSample::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateFilter();
		}
	}

	void _PCdownSample::updateFilter(void)
	{
		IF_(!check());

		// TODO: downsample point-cloud snapshots using m_rVoxel.
	}

}
