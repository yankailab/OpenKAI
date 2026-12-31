// FilterBase.h
// Created on: Nov 18, 2015
// Author: yankai

#ifndef OPENKAI_FILTER_FILTER_BASE_H
#define OPENKAI_FILTER_FILTER_BASE_H

#include "../Base/common.h"

#include <vector>
#include <cstddef>

namespace kai
{
	template <class T>
	class FilterBase
	{
	public:
		FilterBase()
		{
		}

		virtual ~FilterBase()
		{
		}

		virtual T update(T input)
		{
			m_output = input;
			return m_output;
		}

		virtual void add(T input)
		{
			m_vV.push_back(input);
			if (m_nW <= 0)
			{
				return;
			}

			if (m_vV.size() > static_cast<size_t>(m_nW))
			{
				m_vV.erase(m_vV.begin(), m_vV.end() - m_nW);
			}
		}

		virtual void reset(void)
		{
			m_output = 0;
			m_vV.clear();
			m_variance = 0;
		}

		virtual T get(void)
		{
			return m_output;
		}

	protected:
		T m_output; // output
		std::vector<T> m_vV; // trajectory
		int m_nW = 0; // window length
		T m_variance;
	};

}
#endif
