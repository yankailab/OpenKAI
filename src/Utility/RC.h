#ifndef OPENKAI_UTILITY_RC_H
#define OPENKAI_UTILITY_RC_H

#include "../Base/common.h"
#include "../Base/macro.h"

#include <cstdint>
#include <vector>

namespace kai
{

	struct RC_CHANNEL
	{
		void update(void)
		{
			m_bH = m_rawH - m_rawM;
			m_bH = 0.5 / m_bH;

			m_bL = m_rawM - m_rawL;
			m_bL = 0.5 / m_bL;
		}

		void set(uint16_t raw)
		{
			m_raw = constrain<uint16_t>(raw, m_rawL, m_rawH);

			const int dRaw = static_cast<int>(m_raw) - static_cast<int>(m_rawM);
			if (abs(dRaw) < m_rawDz)
			{
				m_normalizedValue = 0.5;
			}
			else
			{
				if (dRaw > 0)
				{
					m_normalizedValue = static_cast<float>(dRaw) * m_bH + 0.5;
				}
				else
				{
					m_normalizedValue = 0.5 + static_cast<float>(dRaw) * m_bL;
				}
			}

			IF_(m_vDiv.empty());

			int division = 0;
			for (int d : m_vDiv)
			{
				if (m_raw < d)
				{
					break;
				}
				division++;
			}
			m_iDivision = division;
		}

		float normalizedValue(void)
		{
			return m_normalizedValue;
		}

		int raw(void)
		{
			return m_raw;
		}

		uint16_t division(void)
		{
			return m_iDivision;
		}

		uint8_t m_iChan = 0;

		uint16_t m_rawL = 500;
		uint16_t m_rawM = 1500;
		uint16_t m_rawH = 2500;
		uint16_t m_raw = m_rawM;
		uint16_t m_rawDz = 1;
		float m_bH;
		float m_bL;
		float m_normalizedValue = 0.5; // normalized to 0.0 ~ 1.0

		vector<int> m_vDiv;
		int m_iDivision = 0;
	};

}
#endif
