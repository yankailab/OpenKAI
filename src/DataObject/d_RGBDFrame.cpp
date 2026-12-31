/*
 * d_RGBDFrame.cpp
 *
 *  Created on: Sep 28, 2026
 *      Author: yankai
 */

#include "d_RGBDFrame.h"

namespace kai
{
	d_RGBDFrame::d_RGBDFrame()
	{
	}

	d_RGBDFrame::~d_RGBDFrame()
	{
	}

	void d_RGBDFrame::set(const Mat &rgb, const Mat &depth, uint64_t tStamp)
	{
		std::unique_lock lock(m_sMutex);
		rgb.copyTo(m_mRGB);
		depth.copyTo(m_mD);
		updateTstamp(tStamp);
	}

	uint64_t d_RGBDFrame::get(Mat &rgb, Mat &depth)
	{
		std::shared_lock lock(m_sMutex);
		m_mRGB.copyTo(rgb);
		m_mD.copyTo(depth);
		return getTstamp();
	}

	void d_RGBDFrame::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjBase::console(pConsole);
	}

}
