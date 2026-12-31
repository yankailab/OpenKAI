// w_PCCrop.cpp
// Created on: Sept 3, 2020
// Author: yankai

#include "w_PCCrop.h"

#include <set>

namespace kai
{

	w_PCCrop::w_PCCrop()
	{
	}

	w_PCCrop::~w_PCCrop()
	{
	}

	bool w_PCCrop::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		const json *pJF = jK(config, "vFilter");
		IF_F(!pJF || !pJF->is_object());
		const json &jF = *pJF;
		m_vFilter.clear();

		for (auto it = jF.begin(); it != jF.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			POINTCLOUD_VOL volume;
			volume.init();
			volume.m_name = it.key();
			jKv(jEntry, "type", reinterpret_cast<int &>(volume.m_type));
			jKv(jEntry, "bInside", volume.m_bInside);
			jKv<float>(jEntry, "vX", volume.m_vX);
			jKv<float>(jEntry, "vY", volume.m_vY);
			jKv<float>(jEntry, "vZ", volume.m_vZ);
			jKv<float>(jEntry, "vC", volume.m_vC);
			jKv<float>(jEntry, "vR", volume.m_vR);
			m_vFilter.push_back(volume);
		}

		return true;
	}

	bool w_PCCrop::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		return true;
	}

	bool w_PCCrop::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		json &filters = config["vFilter"];
		if (!filters.is_object())
		{
			filters = json::object();
		}

		std::set<string> filterNames;
		for (const POINTCLOUD_VOL &filter : m_vFilter)
		{
			filterNames.insert(filter.m_name);
			json &entry = filters[filter.m_name];
			if (!entry.is_object())
			{
				entry = json::object();
			}
			entry["type"] = static_cast<int>(filter.m_type);
			entry["bInside"] = filter.m_bInside;
			entry["vX"] = {filter.m_vX.x(), filter.m_vX.y()};
			entry["vY"] = {filter.m_vY.x(), filter.m_vY.y()};
			entry["vZ"] = {filter.m_vZ.x(), filter.m_vZ.y()};
			entry["vC"] = {filter.m_vC.x(), filter.m_vC.y(), filter.m_vC.z()};
			entry["vR"] = {filter.m_vR.x(), filter.m_vR.y()};
		}

		for (auto it = filters.begin(); it != filters.end();)
		{
			if (it.value().is_object() && filterNames.count(it.key()) == 0)
			{
				it = filters.erase(it);
			}
			else
			{
				++it;
			}
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCCrop::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCCrop::check(void)
	{
		return w_ModuleBase::check();
	}

	void w_PCCrop::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateFilter();
		}
	}

	void w_PCCrop::updateFilter(void)
	{
		IF_(!check());

		// TODO: filter point-cloud snapshots through bFilter.
	}

	bool w_PCCrop::bFilter(Vector3d &vP)
	{
		for (POINTCLOUD_VOL v : m_vFilter)
		{
			Vector3f vf = Vector3f::Zero();
			vf = vP.cast<float>();
			IF_CONT(v.bValid(vf));
			return false;
		}

		return true;
	}

}
