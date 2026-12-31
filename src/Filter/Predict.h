// Predict.h
// Created on: Mar 18, 2021
// Author: yankai

#ifndef OPENKAI_FILTER_PREDICT_H
#define OPENKAI_FILTER_PREDICT_H

#include "FilterBase.h"

#include <cstddef>

namespace kai
{

	template <class T>
	class Predict : public FilterBase<T>
	{
	public:
		Predict()
		{
			FilterBase<T>::m_nW = 2;
		}

		virtual ~Predict() override
		{
		}

		bool init(T kT = 1)
		{
			m_kT = kT;
			FilterBase<T>::reset();
			return true;
		}

		using FilterBase<T>::update;

		T update(T input, T dT)
		{
			FilterBase<T>::add(input);

			if (FilterBase<T>::m_vV.size() < static_cast<size_t>(FilterBase<T>::m_nW))
			{
				FilterBase<T>::m_output = input;
				return FilterBase<T>::m_output;
			}

			const size_t count = FilterBase<T>::m_vV.size();
			T p = FilterBase<T>::m_vV.at(count - 2);
			T q = FilterBase<T>::m_vV.at(count - 1);

			FilterBase<T>::m_output = q + (q - p) * dT * m_kT;
			return FilterBase<T>::m_output;
		}

	protected:
		T m_kT = 1;
	};

}
#endif
