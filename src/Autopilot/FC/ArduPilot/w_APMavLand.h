#ifndef OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_LAND_H
#define OPENKAI_AUTOPILOT_FC_ARDU_PILOT_W_AP_MAV_LAND_H

#include "w_APMavFollow.h"
#include "../../../Utility/utilEvent.h"
#include "../../../DataObject/d_PCLFrame.h"

#include <algorithm>
#include <cfloat>
#include <string>
#include <vector>

namespace kai
{
	struct AP_LAND_TAG
	{
		float getDist(float s)
		{
			const float c = std::clamp(s, m_vSize.x(), m_vSize.y());
			return ((m_vSize.y() - c) / m_vSize.norm()) * m_vKdist.norm() + m_vKdist.x();
		}

		string m_configKey;
		int m_id = -1;
		int m_priority = 0;
		Vector2f m_vSize = {0, FLT_MAX}; // effective size range
		Vector2f m_vKdist = Vector2f::Zero(); // translate size into distance
	};

	class w_APMavLand : public w_APMavFollow
	{
	public:
		w_APMavLand();
		~w_APMavLand() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void update(void) override;

		bool bComplete(void);

	protected:
		virtual void onPause(void) override;

		virtual void updatePID(void) override;
		virtual AP_LAND_TAG *getTag(int id);
		virtual bool findTag(void);
		virtual void updateMove(void);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_APMavLand *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_PCLFrame *m_pPCLin = nullptr;
		Vector2f m_vDSRange = Vector2f::Zero();

		vector<AP_LAND_TAG> m_vTags;
		AP_LAND_TAG *m_pTag = nullptr;
		Vector2f m_vFov = Vector2f::Zero(); // cam FOV horiz/vert

		Vector4f m_vComplete = Vector4f::Zero(); // complete condition for vPtarget
		float m_zrK = 1.0;
	};
}
#endif
