/*
 * w_PCRegistGlobal.h
 *
 *  Created on: Sept 6, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_GLOBAL_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_GLOBAL_H

#include "../Pipeline/_PCtransform.h"
#include "../../../../DataObject/d_PCLFrame.h"
#include <open3d/pipelines/registration/FastGlobalRegistration.h>
using namespace open3d::pipelines::registration;

namespace kai
{

	class w_PCRegistGlobal : public w_ModuleBase
	{
	public:
		w_PCRegistGlobal();
		virtual ~w_PCRegistGlobal();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void);
		virtual bool check(void);
		virtual void console(void *pConsole);

	private:
		std::shared_ptr<Feature> preprocess(open3d::geometry::PointCloud &pc);
		void updateRegistration(void);
		virtual void update(void);
		static void *getUpdate(void *pInstance)
		{
			((w_PCRegistGlobal *)pInstance)->update();
			return NULL;
		}

	protected:
		double m_rNormal = 0.2;
		double m_rFeature = 0.5;
		int m_maxNNnormal = 30;
		int m_maxNNfpfh = 100;

		d_PCLFrame *m_pSrcin = nullptr;
		d_PCLFrame *m_pTgtin = nullptr;
		RegistrationResult m_rr;
		_PCtransform *m_pTf = nullptr;
		double m_lastFit = 0.0;
	};

}
#endif
