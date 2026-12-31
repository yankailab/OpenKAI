#ifndef OPENKAI_UTILITY_UTIL_VAR_H
#define OPENKAI_UTILITY_UTIL_VAR_H

namespace kai
{
	template <typename T>
	struct VAR_WR
	{
		void init(T writeValue, T readValue)
		{
			m_vW = writeValue;
			m_vR = readValue;
		}

		void setRead(T value)
		{
			m_vR = value;
		}

		void setWrite(T value)
		{
			m_vW = value;
		}

		T getRead(void)
		{
			return m_vR;
		}

		T getWrite(void)
		{
			return m_vW;
		}

		bool bWritten(void)
		{
			return (m_vR == m_vW);
		}

		T m_vR; // value read out
		T m_vW; // value to be written
	};

}
#endif
