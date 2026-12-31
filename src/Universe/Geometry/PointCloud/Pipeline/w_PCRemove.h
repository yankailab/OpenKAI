/*
 * w_PCRemove.h
 *
 *  Created on: Sept 3, 2020
 *      Author: yankai
 */

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_REMOVE_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_REMOVE_H

#include "../../../w_TransformRigid.h"

namespace kai
{

	class w_PCRemove : public w_ModuleBase
	{
	public:
		w_PCRemove();
		virtual ~w_PCRemove();

		virtual bool loadConfig(void) override;
		bool link(InstanceMgr *pM) override;
		bool saveConfig(bool bExport) override;
		virtual bool start(void);
		virtual bool check(void);

	private:
		virtual void update(void);
		void updateFilter(void);
		static void *getUpdate(void *pInstance)
		{
			((w_PCRemove *)pInstance)->update();
			return NULL;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		int m_nP = 16;
		double m_r = 0.05;
	};

}
#endif
