// Median.h
// Created on: Nov 18, 2015
// Author: yankai

#ifndef OPENKAI_FILTER_MEDIAN_H
#define OPENKAI_FILTER_MEDIAN_H

#include "FilterBase.h"

#include <algorithm>
#include <cstddef>
#include <vector>

namespace kai
{

	template <class T>
	class Median : public FilterBase<T>
	{
	public:
		Median()
		{
			FilterBase<T>::m_nW = 3;
		}

		virtual ~Median() override
		{
		}

		bool init(int nW)
		{
			if (nW < 1)
			{
				nW = 1;
			}

			FilterBase<T>::m_nW = nW;
			m_iMid = FilterBase<T>::m_nW / 2;
			FilterBase<T>::reset();
			return true;
		}

		T update(T input) override
		{
			if (FilterBase<T>::m_nW == 1)
			{
				return FilterBase<T>::update(input);
			}

			FilterBase<T>::add(input);

			if (FilterBase<T>::m_vV.size() < static_cast<size_t>(FilterBase<T>::m_nW))
			{
				FilterBase<T>::m_output = input;
				return FilterBase<T>::m_output;
			}

			m_vSort = FilterBase<T>::m_vV;
			std::sort(m_vSort.begin(), m_vSort.end());
			FilterBase<T>::m_output = m_vSort.at(m_iMid);

			return FilterBase<T>::m_output;
		}

		void reset(void) override
		{
			FilterBase<T>::reset();
			m_vSort.clear();
		}

	private:
		int m_iMid = 1;
		std::vector<T> m_vSort;
	};

}
#endif
