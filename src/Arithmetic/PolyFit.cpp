// PolyFit.cpp
// Created on: Sept 12, 2018
// Author: yankai

#include "PolyFit.h"

#include <cmath>

namespace kai
{

	PolyFit::PolyFit()
	{
	}

	PolyFit::~PolyFit()
	{
		DEL(m_pY);
		DEL(m_pPoly);

		gsl_multifit_linear_free(m_gWS);
		gsl_matrix_free(m_gX);
		gsl_matrix_free(m_gCov);
		gsl_vector_free(m_gY);
		gsl_vector_free(m_gC);
	}

	bool PolyFit::init(int sampleCount, int nDeg)
	{
		m_nSamples = sampleCount;
		m_pY = new double[m_nSamples];

		m_nDeg = nDeg;
		m_pPoly = new double[m_nDeg];

		m_gX = gsl_matrix_alloc(m_nSamples, m_nDeg);
		m_gY = gsl_vector_alloc(m_nSamples);
		m_gC = gsl_vector_alloc(m_nDeg);
		m_gCov = gsl_matrix_alloc(m_nDeg, m_nDeg);
		m_gWS = gsl_multifit_linear_alloc(m_nSamples, m_nDeg);

		return true;
	}

	void PolyFit::setSample(int i, double y)
	{
		IF_(i >= m_nSamples);

		m_pY[i] = y;
	}

	void PolyFit::fit(void)
	{
		double chisq;
		int sampleIdx;
		int degreeIdx;

		for (sampleIdx = 0; sampleIdx < m_nSamples; sampleIdx++)
		{
			for (degreeIdx = 0; degreeIdx < m_nDeg; degreeIdx++)
			{
				gsl_matrix_set(m_gX, sampleIdx, degreeIdx, std::pow(sampleIdx, degreeIdx));
			}
			gsl_vector_set(m_gY, sampleIdx, m_pY[sampleIdx]);
		}

		gsl_multifit_linear(m_gX, m_gY, m_gC, m_gCov, &chisq, m_gWS);

		for (sampleIdx = 0; sampleIdx < m_nDeg; sampleIdx++)
		{
			m_pPoly[sampleIdx] = gsl_vector_get(m_gC, sampleIdx);
		}
	}

	double PolyFit::yPoly(int x)
	{
		double y = 0;
		double pow = 1.0;

		for (int i = 0; i < m_nDeg; i++)
		{
			y += m_pPoly[i] * pow;
			pow *= static_cast<double>(x);
		}

		return y;
	}

}
