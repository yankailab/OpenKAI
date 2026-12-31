// w_Remap.h
// Created on: May 7, 2021
// Author: yankai

#ifndef OPENKAI_VISION_PIPELINE_W_REMAP_H
#define OPENKAI_VISION_PIPELINE_W_REMAP_H

#include "../w_RGBBase.h"

#include <string>

namespace kai
{

	class w_Remap : public w_RGBBase
	{
	public:
		w_Remap();
		virtual ~w_Remap() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

		bool setCamMat(const Mat &mC, const Mat &mD);
		bool scaleCamMat(void);
		// void updateCamMat(void);
		Vector2d getF(void);
		Vector2d getC(void);
		Vector2f getFf(void);
		Vector2f getCf(void);
		Mat mC(void);
		Mat mCscaled(void);
		Mat mD(void);

	private:
		void filter(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Remap *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		bool m_bReady = false;
		string m_fCalib = "";

		// original camera matrix
		Mat m_mC; // Intrinsic
		Mat m_mCscaled; // scaled with input image size
		Mat m_mD; // Distortion
		// Remap
		Mat m_m1;
		Mat m_m2;
	};

}
#endif
