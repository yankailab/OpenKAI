// Average.h
// Created on: Nov 18, 2015
// Author: yankai

#ifndef OPENKAI_FILTER_AVERAGE_H
#define OPENKAI_FILTER_AVERAGE_H

#include "FilterBase.h"

namespace kai
{

	template <class T>
	class Average : public FilterBase<T>
	{
	public:
		Average()
		{
			FilterBase<T>::m_nW = 2;
		}

		virtual ~Average() override
		{
		}

		bool init(int nW)
		{
			if (nW < 1)
			{
				nW = 1;
			}

			FilterBase<T>::m_nW = nW;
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

			T tot = 0.0;
			for (const auto &value : FilterBase<T>::m_vV)
			{
				tot += value;
			}

			FilterBase<T>::m_output = tot / static_cast<T>(FilterBase<T>::m_vV.size());
			return FilterBase<T>::m_output;
		}
	};

}
#endif
