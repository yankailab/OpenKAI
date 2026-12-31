/*
 * Destimator.cpp
 *
 *  Created on: Mar 22, 2021
 *      Author: yankai
 */

#include "Destimator.h"

namespace kai
{

	Destimator::Destimator()
	{
	}

	Destimator::~Destimator()
	{
	}

	bool Destimator::loadConfig(void)
	{
		IF_F(!this->Base::loadConfig());

		return true;
	}

	bool Destimator::saveConfig(bool bExport)
	{
		IF_F(!Base::saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	double Destimator::v(int x)
	{
		return 0.0; // m_vOut;
	}

}
