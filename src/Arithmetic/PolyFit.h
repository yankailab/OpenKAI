// PolyFit.h
// Created on: Sept 12, 2018
// Author: yankai

#ifndef OPENKAI_ARITHMETIC_POLY_FIT_H
#define OPENKAI_ARITHMETIC_POLY_FIT_H

#include "../Base/common.h"

#include <gsl/gsl_multifit.h>

namespace kai
{

	class PolyFit
	{
	public:
		PolyFit();
		virtual ~PolyFit();

		virtual bool init(int sampleCount, int nDeg);
		virtual void setSample(int i, double y);
		virtual void fit(void);
		virtual double yPoly(int x);

	protected:
		gsl_multifit_linear_workspace *m_gWS = nullptr;
		gsl_matrix *m_gCov = nullptr;
		gsl_matrix *m_gX = nullptr;
		gsl_vector *m_gY = nullptr;
		gsl_vector *m_gC = nullptr;

		int m_nSamples = 0;
		int m_nDeg = 2;
		double *m_pY = nullptr;
		double *m_pPoly = nullptr;
	};

}
#endif
