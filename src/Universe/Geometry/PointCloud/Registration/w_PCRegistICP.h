/*
 * w_PCRegistICP.h
 *
 *  Created on: Sept 6, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_ICP_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_W_PC_REGIST_ICP_H

#include "../Pipeline/_PCtransform.h"
#include "../../../../DataObject/d_PCLFrame.h"
namespace kai
{
	using namespace open3d::pipelines::registration;
}

namespace kai
{

	enum PCREGIST_ICP_EST
	{
		icp_p2point = 0,
		icp_p2plane = 1,
	};

	class w_PCRegistICP : public w_ModuleBase
	{
	public:
		w_PCRegistICP();
		virtual ~w_PCRegistICP() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void console(void *pConsole) override;

	private:
		void updateRegistration(void);
		virtual void update(void) override;
		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_PCRegistICP *>(pInstance))->update();
			return nullptr;
		}

	protected:
		float m_thr = 0.02; // ICP threshold
		PCREGIST_ICP_EST m_est = icp_p2point;
		d_PCLFrame *m_pSrcin = nullptr;
		d_PCLFrame *m_pTgtin = nullptr;
		RegistrationResult m_rr;
		_PCtransform *m_pTf = nullptr;
		double m_lastFit = 0.0;
	};

}
#endif
