/*
 * d_LineFrame.cpp
 *
 *  Created on: Sep 28, 2026
 *      Author: yankai
 */

#include "d_LineFrame.h"

namespace kai
{
	d_LineFrame::d_LineFrame()
	{
	}

	d_LineFrame::~d_LineFrame()
	{
	}

	void d_LineFrame::set(const vector<GEOMETRY_LINE> &src, uint64_t tStamp)
	{
		std::unique_lock lock(m_sMutex);
		m_vLines = src;
		updateTstamp(tStamp);
	}

	uint64_t d_LineFrame::get(vector<GEOMETRY_LINE> &dest)
	{
		std::shared_lock lock(m_sMutex);
		dest = m_vLines;
		return getTstamp();
	}

	void d_LineFrame::console(void *pConsole)
	{
		NULL_(pConsole);
		d_DataObjBase::console(pConsole);
	}

}
