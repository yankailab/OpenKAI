// d_RGBFrame.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_RGB_FRAME_H
#define OPENKAI_DATA_OBJECT_D_RGB_FRAME_H

#include "d_DataObjBase.h"

#include <cstdint>
#include <shared_mutex>

namespace kai
{
	class d_RGBFrame : public d_DataObjBase
	{
	public:
		d_RGBFrame();
		virtual ~d_RGBFrame() override;
		void console(void *pConsole) override;

		void set(const Mat &src, uint64_t tStamp = 0);
		uint64_t get(Mat &dest);

	private:
		Mat m_mRGB;
		std::shared_mutex m_sMutex;
	};

}
#endif
