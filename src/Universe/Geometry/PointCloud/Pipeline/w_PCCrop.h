// w_PCCrop.h
// Created on: Sept 3, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_CROP_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_CROP_H

#include "../../../w_TransformRigid.h"
#include "../../../../Base/macro.h"

#include <string>
#include <vector>

namespace kai
{

	enum POINTCLOUD_VOL_TYPE
	{
		pc_vol_box = 0,
		pc_vol_ball = 1,
		pc_vol_cylinder = 2,
	};

	struct POINTCLOUD_VOL
	{
		void init(void)
		{
			m_type = pc_vol_ball;
			m_bInside = false;
			m_vX.setZero();
			m_vY.setZero();
			m_vZ.setZero();
			m_vC.setZero();
			m_vR.setZero();
		}

		bool bValid(Vector3f &vP)
		{
			bool bInside = true;

			if (m_type == pc_vol_box)
			{
				if (vP.x() < m_vX.x())
				{
					bInside = false;
				}
				if (vP.x() > m_vX.y())
				{
					bInside = false;
				}
				if (vP.y() < m_vY.x())
				{
					bInside = false;
				}
				if (vP.y() > m_vY.y())
				{
					bInside = false;
				}
				if (vP.z() < m_vZ.x())
				{
					bInside = false;
				}
				if (vP.z() > m_vZ.y())
				{
					bInside = false;
				}
			}
			else if (m_type == pc_vol_ball)
			{
				Vector3f vR = vP - m_vC;
				const float r = vR.norm();
				if (r < m_vR.x())
				{
					bInside = false;
				}
				if (r > m_vR.y())
				{
					bInside = false;
				}
			}
			else if (m_type == pc_vol_cylinder)
			{
				Vector3f vR = vP - m_vC;
				vR.z() = 0.0;
				const float r = vR.norm();
				if (r < m_vR.x())
				{
					bInside = false;
				}
				if (r > m_vR.y())
				{
					bInside = false;
				}
			}

			IF_F(m_bInside != bInside);
			return true;
		}

		string m_name; // Configuration entry key.
		POINTCLOUD_VOL_TYPE m_type;
		bool m_bInside; // true: inside valid

		Vector2f m_vX = Vector2f::Zero();
		Vector2f m_vY = Vector2f::Zero();
		Vector2f m_vZ = Vector2f::Zero();

		Vector3f m_vC = Vector3f::Zero();
		Vector2f m_vR = Vector2f::Zero();
	};

	class w_PCCrop : public w_ModuleBase
	{
	public:
		w_PCCrop();
		virtual ~w_PCCrop() override;

		virtual bool loadConfig(void) override;
		bool link(InstanceMgr *pM) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

	private:
		virtual void update(void) override;
		void updateFilter(void);
		virtual bool bFilter(Vector3d &vP);

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_PCCrop *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		vector<POINTCLOUD_VOL> m_vFilter;
	};

}
#endif
