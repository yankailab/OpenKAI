#include "w_APMavLand.h"

#include <cmath>

namespace kai
{

	w_APMavLand::w_APMavLand()
	{
		m_vDSRange.setZero();

		m_vFov = Vector2f(60, 60);

		m_vComplete = Vector4f(0.1, 0.1, 0.3, 3.0);
	}

	w_APMavLand::~w_APMavLand()
	{
	}

	bool w_APMavLand::loadConfig(void)
	{
		IF_F(!this->w_APMavFollow::loadConfig());
		const json &config = *m_pJ;

		jKv<float>(config, "vDSRange", m_vDSRange);
		jKv<float>(config, "vFov", m_vFov);
		jKv<float>(config, "vComplete", m_vComplete);
		jKv(config, "zrK", m_zrK);

		// uint64_t ieHdg = kNsPerSec;
		// jKv(j,"ieHdgNs",ieHdg);//""
		// m_ieHdgCmd.init(ieHdg);

		m_pTag = nullptr;
		m_vTags.clear();
		const json *pJc = jK(config, "tags");
		OPENKAI_RETURN_IF(!pJc || !pJc->is_object(), true);
		const json &jc = *pJc;

		for (auto it = jc.begin(); it != jc.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			AP_LAND_TAG tag;
			tag.m_configKey = it.key();
			jKv(jEntry, "id", tag.m_id);
			jKv(jEntry, "priority", tag.m_priority);
			jKv<float>(jEntry, "vSize", tag.m_vSize);
			jKv<float>(jEntry, "vKdist", tag.m_vKdist);
			m_vTags.push_back(tag);
		}

		return true;
	}

	bool w_APMavLand::saveConfig(bool bExport)
	{
		IF_F(!w_APMavFollow::saveConfig(false));

		json &config = *m_pJ;
		config["vDSRange"] = {m_vDSRange[0], m_vDSRange[1]};
		config["vFov"] = {m_vFov[0], m_vFov[1]};
		config["vComplete"] = {m_vComplete[0], m_vComplete[1], m_vComplete[2], m_vComplete[3]};
		config["zrK"] = m_zrK;

		json &tags = config["tags"];
		if (!tags.is_object())
		{
			tags = json::object();
		}
		for (size_t tagIdx = 0; tagIdx < m_vTags.size(); ++tagIdx)
		{
			AP_LAND_TAG &entry = m_vTags[tagIdx];
			if (entry.m_configKey.empty())
			{
				entry.m_configKey = std::to_string(tagIdx);
				while (tags.contains(entry.m_configKey))
				{
					entry.m_configKey += "_";
				}
			}
			json &value = tags[entry.m_configKey];
			if (!value.is_object())
			{
				value = json::object();
			}
			value["id"] = entry.m_id;
			value["priority"] = entry.m_priority;
			value["vSize"] = {entry.m_vSize[0], entry.m_vSize[1]};
			value["vKdist"] = {entry.m_vKdist[0], entry.m_vKdist[1]};
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavLand::link(InstanceMgr *pM)
	{
		IF_F(!this->w_APMavFollow::link(pM));
		const json &config = *m_pJ;

		string instanceName = "";
		jKv(config, "d_PCLFrameIn", instanceName);
		m_pPCLin = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));

		return true;
	}

	bool w_APMavLand::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_APMavLand::check(void)
	{
		NULL_F(m_pPCLin);

		return this->w_APMavFollow::check();
	}

	void w_APMavLand::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateMove();

			if (bComplete())
			{
				setHold();
			}

			OPENKAI_ON_PAUSE;
		}
	}

	bool w_APMavLand::bComplete(void)
	{
		IF_F(!check());
		IF_F(!m_bTarget);

		// NEDH
		IF_F(std::abs(m_vPvar.x() - m_vPsp.x()) > m_vComplete.x());
		IF_F(std::abs(m_vPvar.y() - m_vPsp.y()) > m_vComplete.y());
		IF_F(std::abs(m_vPvar.z()) > m_vComplete.z());
		IF_F(std::abs(dHdg(m_vPvar.w(), m_vPsp.w())) > m_vComplete.z());

		return true;
	}

	void w_APMavLand::onPause(void)
	{
		this->w_APMavFollow::onPause();
		m_pTag = nullptr;
	}

	void w_APMavLand::updatePID(void)
	{
		const uint64_t tNow = getTns();
		const float dTs = (!m_tLastPIDUpdate) ? 0 : (tNow - m_tLastPIDUpdate) * kSecPerNs;
		m_tLastPIDUpdate = tNow;

		m_vSpd.x() = (m_pPitch) ? m_pPitch->update(m_vPvar.x(), m_vPsp.x(), dTs) : 0;
		m_vSpd.y() = (m_pRoll) ? m_pRoll->update(m_vPvar.y(), m_vPsp.y(), dTs) : 0;

		const float dH = dHdg<float>(m_vPsp.w(), m_vPvar.w());
		m_vSpd.w() = (m_pYaw) ? m_pYaw->update(dH, 0.0, dTs) : dH;

		if (m_pAlt)
		{
			m_vSpd.z() = m_pAlt->update(m_vPvar.z(), m_vPsp.z(), dTs);
		}
		else
		{
			const float dX = m_vPvar.x() - m_vPsp.x();
			const float dY = m_vPvar.y() - m_vPsp.y();
			const float r = sqrt(dX * dX + dY * dY);
			m_vSpd.z() = m_vPsp.z() * constrain(1.0 - r * m_zrK, 0.0, 1.0);
		}
	}

	AP_LAND_TAG *w_APMavLand::getTag(int id)
	{
		for (AP_LAND_TAG &tag : m_vTags)
		{
			IF_CONT(tag.m_id != id);
			return &tag;
		}

		return nullptr;
	}

	bool w_APMavLand::findTag(void)
	{
		IF_F(!check());
		m_pTag = nullptr;
		m_vPvar = m_vPsp;

		vector<BBOX_OBJ> vObjects;
		Vector3f vDim;
		IF_F(!readTargetObjects(m_pBBin, vObjects, vDim));

		const uint64_t tNow = getTns();
		uint64_t tNewest = 0;
		const BBOX_OBJ *pTarget = nullptr;
		int priority = INT_MAX;
		for (const BBOX_OBJ &object : vObjects)
		{
			IF_CONT(object.m_type != obj_tag || !object.m_vPos.allFinite() ||
			        !bTargetFresh(object, tNow));
			AP_LAND_TAG *pTag = getTag(object.getTopClassID());
			IF_CONT(!pTag || object.m_tStamp < tNewest);
			IF_CONT(object.m_tStamp == tNewest && pTag->m_priority > priority);
			IF_CONT(!getTargetBB(object, vDim, m_vTargetBB));

			pTarget = &object;
			tNewest = object.m_tStamp;
			m_pTag = pTag;
			priority = pTag->m_priority;
		}
		NULL_F(pTarget);

		// Tags store pixel center/radius and heading in pos.z (degrees).
		const float x = pTarget->m_vPos.x() / vDim.x();
		const float y = pTarget->m_vPos.y() / vDim.y();
		const float area = (m_vTargetBB.z() - m_vTargetBB.x()) *
			                   (m_vTargetBB.w() - m_vTargetBB.y());
		const float dTs = m_pT->getDtNs() * kSecPerNs;
		const float fX = m_fX.update(x, dTs);
		const float fY = m_fY.update(y, dTs);
		const float fA = m_fZ.update(area, dTs);
		const float fH = m_fH.update(pTarget->m_vPos.z(), dTs);
		m_tTargetUpdate = pTarget->m_tStamp;

		// Convert normalized image position to world-relative position.
		m_vPvar.z() = m_pTag->getDist(fA);
		m_vPvar.x() = m_vPvar.z() * tan((fY - 0.5) * m_vFov.y() * kRadPerDeg);
		m_vPvar.y() = m_vPvar.z() * tan((fX - 0.5) * m_vFov.x() * kRadPerDeg);
		m_vPvar.w() = fH;

		return true;
	}

	void w_APMavLand::updateMove(void)
	{
		IF_(!check());

		if (m_apMount.m_bEnable)
		{
			m_pAP->setMount(m_apMount);
		}

		m_bTarget = findTag();

		if (!m_bTarget)
		{
			m_vSpd.x() = 0;
			m_vSpd.y() = 0;
			m_vSpd.z() = m_vPsp.z();
			m_vSpd.w() = 0;
			setVlocal(m_vSpd, false, false);
			return;
		}

		// move command
		updatePID();
		setVlocal(m_vSpd, false, false);

		// change yaw command
		// IF_(!m_ieHdgCmd.update(m_pT->getTfromNs()));
		// IF_(abs(m_vSpd.w()) < m_vComplete.w());

		setHold();
		// setHdg(m_vSpd.w() * kRadPerDeg, 0, true, false);
		m_pT->sleepT(kNsPerSec);
	}

}
