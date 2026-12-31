// w_Morphology.h
// Created on: March 11, 2019
// Author: yankai

#ifndef OPENKAI_VISION_PIPELINE_W_MORPHOLOGY_H
#define OPENKAI_VISION_PIPELINE_W_MORPHOLOGY_H

#include "../w_RGBBase.h"

#include <string>
#include <vector>

namespace kai
{

	struct IMG_MORPH
	{
		string m_name;
		int m_morphOp;
		int m_nItr;
		int m_kShape;
		int m_kW;
		int m_kH;
		int m_aX;
		int m_aY;
		Mat m_kernel;

		void init(void)
		{
			m_morphOp = cv::MORPH_OPEN;
			m_nItr = 1;
			m_kShape = cv::MORPH_RECT;
			m_kW = 3;
			m_kH = 3;
			m_aX = -1;
			m_aY = -1;
		}

		void updateKernel(void)
		{
			m_kernel = getStructuringElement(m_kShape, cv::Size(m_kW, m_kH), cv::Point(m_aX, m_aY));
		}
	};

	class w_Morphology : public w_RGBBase
	{
	public:
		w_Morphology();
		virtual ~w_Morphology() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Morphology *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		vector<IMG_MORPH> m_vFilter;
	};

}
#endif
