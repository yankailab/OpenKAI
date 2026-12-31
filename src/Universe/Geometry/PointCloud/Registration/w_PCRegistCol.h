/*
 * w_PCRegistCol.h
 *
 *  Created on: Sept 6, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_COL_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_COL_H

#include "../../../w_TransformRigid.h"
#include "../../../../DataObject/d_PCLFrame.h"
#include <open3d/pipelines/registration/ColoredICP.h>
using namespace open3d::pipelines::registration;

namespace kai
{

	class w_PCRegistCol : public w_ModuleBase
	{
	public:
		w_PCRegistCol();
		virtual ~w_PCRegistCol();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void clear(void);
		virtual void console(void *pConsole);

		virtual void updatePC(void);

		double updateRegistration(open3d::geometry::PointCloud* pSrc, open3d::geometry::PointCloud* pTgt, Eigen::Matrix4d* pTresult = NULL);

	private:
		bool updateRegistration(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_PCRegistCol *)pInstance)->update();
			return NULL;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		double m_maxDistance = 0.1;
		double m_rNormal = 0.2;
		int m_maxNNnormal = 30;
		double m_rFitness = 1e-6;
		double m_rRMSE = 1e-6;
		int m_maxIter = 30;

		// voxel down frame buf
		double m_rVoxel = 0.1;

		d_PCLFrame *m_pPCLout = nullptr;
		d_PCLFrame *m_pPCLin = nullptr;
		RegistrationResult m_rr;
		double m_minFit = 0.0;
	};

}
#endif
