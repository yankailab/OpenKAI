// w_Threshold.h
// Created on: March 12, 2019
// Author: yankai

#ifndef OPENKAI_VISION_PIPELINE_W_THRESHOLD_H
#define OPENKAI_VISION_PIPELINE_W_THRESHOLD_H

#include "../w_RGBBase.h"

#include <string>
#include <vector>

namespace kai
{

	enum IMG_THR_TYPE
	{
		img_thr,
		img_thr_adaptive,
	};

	struct IMG_THRESHOLD
	{
		string m_name;
		int m_type;
		double m_vMax;
		int m_method;
		bool m_bAutoThr;
		double m_thr;
		int m_thrType;
		int m_blockSize;
		double m_c;

		void init(void)
		{
			m_type = img_thr_adaptive;
			m_vMax = 1.0;
			m_bAutoThr = false;
			m_thr = 0.0;
			m_method = ADAPTIVE_THRESH_GAUSSIAN_C; // ADAPTIVE_THRESH_MEDIAN_C
			m_thrType = THRESH_BINARY; // THRESH_BINARY_INV
			m_blockSize = 3;
			m_c = 0.0;
		}
	};

	class w_Threshold : public w_RGBBase
	{
	public:
		w_Threshold();
		virtual ~w_Threshold() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Threshold *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		vector<IMG_THRESHOLD> m_vFilter;
	};

}
#endif
