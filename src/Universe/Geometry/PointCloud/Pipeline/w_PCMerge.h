// w_PCMerge.h
// Created on: May 24, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_MERGE_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_MERGE_H

#include "../../../w_TransformRigid.h"
#include "../../../../DataObject/d_PCLFrame.h"

#include <cstdint>
#include <vector>

namespace kai
{

	class w_PCMerge : public w_ModuleBase
	{
	public:
		w_PCMerge();
		virtual ~w_PCMerge() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;
		virtual void clear(void);

	private:
		void updateMerge(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_PCMerge *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		d_PCLFrame *m_pPCLout = nullptr;
		vector<d_PCLFrame *> m_vpPCLin;
		vector<uint64_t> m_vInputStamps;
		vector<vector<GEOMETRY_POINT>> m_vInputPoints;
		float m_rVoxel = 0.0;
	};

}
#endif
