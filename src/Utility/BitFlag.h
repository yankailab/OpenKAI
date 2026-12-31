#ifndef OPENKAI_UTILITY_BIT_FLAG_H
#define OPENKAI_UTILITY_BIT_FLAG_H

#include "../Base/common.h"

#include <cstdint>

namespace kai
{

	struct BIT_FLAG
	{
		bool bClear(void)
		{
			return (m_flag == 0);
		}

		void clearAll(void)
		{
			m_flag = 0;
		}

		void set(int bitIdx)
		{
			m_flag |= (1 << bitIdx);
		}

		void clear(int bitIdx)
		{
			m_flag &= ~(1 << bitIdx);
		}

		bool readBit(int bitIdx, bool bClearAfterRead = false)
		{
			const bool bSet = m_flag & (1 << bitIdx);
			if (bClearAfterRead)
			{
				clear(bitIdx);
			}

			return bSet;
		}

		uint64_t m_flag = 0;
	};

}
#endif
