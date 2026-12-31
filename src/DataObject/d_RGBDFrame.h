// d_RGBDFrame.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_RGBD_FRAME_H
#define OPENKAI_DATA_OBJECT_D_RGBD_FRAME_H

#include "d_DataObjBase.h"

#include <cstdint>
#include <shared_mutex>

namespace kai
{
	class d_RGBDFrame : public d_DataObjBase
	{
	public:
		d_RGBDFrame();
		virtual ~d_RGBDFrame() override;
		void console(void *pConsole) override;

		void set(const Mat &rgb, const Mat &depth, uint64_t tStamp = 0);
		uint64_t get(Mat &rgb, Mat &depth);

	private:
		Mat m_mRGB;
		Mat m_mD;
		std::shared_mutex m_sMutex;
	};

}
#endif
