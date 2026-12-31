/*
 * d_RGBFrame.cpp
 *
 *  Created on: Sep 28, 2026
 *      Author: yankai
 */

#include "d_RGBFrame.h"

namespace kai
{
	d_RGBFrame::d_RGBFrame()
	{
	}

	d_RGBFrame::~d_RGBFrame()
	{
	}

	void d_RGBFrame::set(const Mat &src, uint64_t tStamp)
	{
		std::unique_lock lock(m_sMutex);
		src.copyTo(m_mRGB);
		updateTstamp(tStamp);
	}

	uint64_t d_RGBFrame::get(Mat &dest)
	{
		std::shared_lock lock(m_sMutex);
		m_mRGB.copyTo(dest);
		return getTstamp();
	}

	void d_RGBFrame::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjBase::console(pConsole);
	}

}
