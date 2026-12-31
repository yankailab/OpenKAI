// w_PCLFile.h
// Created on: Sept 3, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_W_PCL_FILE_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_W_PCL_FILE_H

#include "../../w_TransformRigid.h"
#include "../../../DataObject/d_PCLFrame.h"

#include <string>
#include <vector>

namespace kai
{

	class w_PCLFile : public w_ModuleBase
	{
	public:
		w_PCLFile();
		virtual ~w_PCLFile() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		bool link(InstanceMgr *pM) override;
		bool check(void) override;
		virtual void clear(void);
		virtual bool start(void) override;
		bool open(void);
		// Binary little-endian XYZ float32 and RGB uint8. Nonfinite
		// color channels become white; finite channels are clamped to [0, 1].
		// The parent directory must exist. Replace the destination only on success.
		static bool savePLY(const string &path, const vector<GEOMETRY_POINT> &points,
		                    string *error = nullptr);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_PCLFile *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_TransformRigid *m_pTf = nullptr;
		d_PCLFrame *m_pPCLout = nullptr;
		vector<string> m_vfName;
	};

}
#endif
