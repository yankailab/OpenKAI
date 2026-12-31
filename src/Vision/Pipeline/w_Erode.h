// w_Erode.h
// Created on: March 12, 2019
// Author: yankai

#ifndef OPENKAI_VISION_PIPELINE_W_ERODE_H
#define OPENKAI_VISION_PIPELINE_W_ERODE_H

#include "../w_RGBBase.h"

#include <string>
#include <vector>

namespace kai
{

	struct IMG_ERODE
	{
		void init(void)
		{
			m_nItr = 1;
			m_kW = 3;
			m_kH = 3;
			m_aX = -1;
			m_aY = -1;
			m_kShape = cv::MORPH_RECT;
		}

		void updateKernel(void)
		{
			m_kernel = getStructuringElement(m_kShape, cv::Size(m_kW, m_kH), cv::Point(m_aX, m_aY));
		}

		string m_name;
		int m_nItr;
		int m_kShape;
		int m_kW;
		int m_kH;
		int m_aX;
		int m_aY;
		Mat m_kernel;
	};

	class w_Erode : public w_RGBBase
	{
	public:
		w_Erode();
		virtual ~w_Erode() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;

	private:
		void filter(void);
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_Erode *>(pInstance))->update();
			return nullptr;
		}

	protected:
		d_RGBFrame *m_pRGBin = nullptr;
		vector<IMG_ERODE> m_vFilter;
	};

}
#endif
