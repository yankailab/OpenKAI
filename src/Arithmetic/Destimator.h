/*
 * Destimator.h
 *
 *  Created on: Mar 22, 2021
 *      Author: yankai
 */

#ifndef OPENKAI_ARITHMETIC_DESTIMATOR_H
#define OPENKAI_ARITHMETIC_DESTIMATOR_H

#include "../Base/Base.h"
#include "PolyFit.h"

namespace kai
{

	class Destimator : public Base
	{
	public:
		Destimator();
		virtual ~Destimator();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual double v(int x);

	protected:
		PolyFit m_fit;
	};

}
#endif
