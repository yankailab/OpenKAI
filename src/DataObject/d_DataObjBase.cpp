/*
 * d_DataObjBase.cpp
 *
 *  Created on: Sep 28, 2026
 *      Author: yankai
 */

#include "d_DataObjBase.h"

namespace kai
{

	d_DataObjBase::d_DataObjBase()
	{
	}

	d_DataObjBase::~d_DataObjBase()
	{
	}

	void d_DataObjBase::updateTstamp(uint64_t tStamp)
	{
		m_tStamp.store(tStamp ? tStamp : getTns());
	}

	uint64_t d_DataObjBase::getTstamp(void)
	{
		return m_tStamp.load();
	}

}
