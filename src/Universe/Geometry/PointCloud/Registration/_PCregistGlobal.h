/*
 * _PCregistGlobal.h
 *
 *  Created on: Sept 6, 2020
 *      Author: yankai
 */

#ifndef OpenKAI_src_Universe_Geometry_PointCloud_PCregistGlobal_H_
#define OpenKAI_src_Universe_Geometry_PointCloud_PCregistGlobal_H_

#include "../Pipeline/_PCtransform.h"
#include "../../../../DataObject/d_PCLFrame.h"
#include <open3d/pipelines/registration/FastGlobalRegistration.h>
using namespace open3d::pipelines::registration;

namespace kai
{

	class _PCregistGlobal : public w_ModuleBase
	{
	public:
		_PCregistGlobal();
		virtual ~_PCregistGlobal();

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
		static void *getUpdate(void *This)
		{
			((_PCregistGlobal *)This)->update();
			return NULL;
		}

	protected:
		double m_rNormal = 0.2;
		double m_rFeature = 0.5;
		int m_maxNNnormal = 30;
		int m_maxNNfpfh = 100;

		d_PCLFrame *m_pSrcin = nullptr;
		d_PCLFrame *m_pTgtin = nullptr;
		RegistrationResult m_RR;
		_PCtransform *m_pTf = nullptr;
		double m_lastFit = 0.0;
	};

}
#endif
