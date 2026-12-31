#include "w_APMavDepthVision.h"

namespace kai
{

	w_APMavDepthVision::w_APMavDepthVision()
	{
	}

	w_APMavDepthVision::~w_APMavDepthVision()
	{
	}

	bool w_APMavDepthVision::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		m_nROI = 0;
		const json *pJS = jK(config, "sections");
		OPENKAI_RETURN_IF(!pJS || !pJS->is_object(), true);
		const json &jS = *pJS;

		for (auto it = jS.begin(); it != jS.end(); it++)
		{
			const json &jEntry = it.value();
			IF_CONT(!jEntry.is_object());

			IF_F(m_nROI >= kDepthROIs);

			DEPTH_ROI *pR = &m_pROI[m_nROI];
			pR->init();
			pR->m_configKey = it.key();
			jKv(jEntry, "orientation", pR->m_orientation);
			jKv(jEntry, "l", pR->m_roi.x());
			jKv(jEntry, "t", pR->m_roi.y());
			jKv(jEntry, "r", pR->m_roi.z());
			jKv(jEntry, "b", pR->m_roi.w());

			m_nROI++;
		}

		return true;
	}

	bool w_APMavDepthVision::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		json &sections = config["sections"];
		if (!sections.is_object())
		{
			sections = json::object();
		}
		for (int roiIdx = 0; roiIdx < m_nROI; ++roiIdx)
		{
			DEPTH_ROI &roi = m_pROI[roiIdx];
			if (roi.m_configKey.empty())
			{
				roi.m_configKey = std::to_string(roiIdx);
				while (sections.contains(roi.m_configKey))
				{
					roi.m_configKey += "_";
				}
			}
			json &value = sections[roi.m_configKey];
			if (!value.is_object())
			{
				value = json::object();
			}
			value["orientation"] = roi.m_orientation;
			value["l"] = roi.m_roi[0];
			value["t"] = roi.m_roi[1];
			value["r"] = roi.m_roi[2];
			value["b"] = roi.m_roi[3];
		}

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_APMavDepthVision::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		instanceName = "";
		jKv(config, "w_APMavBase", instanceName);
		m_pAP = static_cast<w_APMavBase *>(pM->findModule(instanceName));
		NULL_F(m_pAP);

		instanceName = "";
		jKv(config, "w_RGBDBase", instanceName);
		m_pDV = static_cast<w_RGBDBase *>(pM->findModule(instanceName));
		NULL_F(m_pDV);

		return true;
	}

	void w_APMavDepthVision::update(void)
	{
		NULL_(m_pAP);
		NULL_(m_pAP->getMavlinkStream());
		d_MavlinkStream *pMavlinkout = m_pAP->getMavlinkStream();
		NULL_(m_pDV);

		Vector2f range = m_pDV->getDepthRange();
		mavlink_distance_sensor_t message{};

		for (int roiIdx = 0; roiIdx < m_nROI; roiIdx++)
		{
			DEPTH_ROI *pR = &m_pROI[roiIdx];

			// float d = m_pDV->d(pR->m_roi);
			// if (d <= range.x())
			// 	d = range.y();
			// if (d > range.y())
			// 	d = range.y();
			// pR->m_minD = d;

			message.type = 0;
			message.max_distance = static_cast<uint16_t>(range.y() * 100); // unit: centimeters
			message.min_distance = static_cast<uint16_t>(range.x() * 100);
			message.current_distance = static_cast<uint16_t>(pR->m_minD * 100);
			message.orientation = pR->m_orientation;
			message.covariance = 255;

			pMavlinkout->add<MavDistanceSensor>(message);
			LOG_I("orient: " + i2str(pR->m_orientation) + " minD: " + f2str(pR->m_minD));
		}
	}

}
