// d_UGLIDCellStream.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_UGLID_CELL_STREAM_H
#define OPENKAI_DATA_OBJECT_D_UGLID_CELL_STREAM_H

#include "d_DataObjStream.h"
#include "../Primitive/UUID128.h"

#include <cstddef>
#include <cstdint>

namespace kai
{
	struct UGLID_CELL_T
	{
		// cell ID format:
		// 128 bit width from MSB to LSB
		// [127:126] 2 reserved bits, zero
		// [125:6] forty 3-bit child indices, from level 0 at bits 125:123
		// to level 39 at bits 8:6. Unused path segments are zero.
		// [5:0] 6-bit cell depth (0 = root, 40 = deepest)
		UUID128 m_uglid = 0;
		uint64_t m_tStamp = 0;

		void clear(void)
		{
			m_uglid = 0;
			m_tStamp = 0;
		}

		void set(const UUID128 &id, uint64_t tStamp = 0)
		{
			m_uglid = id;
			if (tStamp == 0)
			{
				m_tStamp = getTns();
			}
			else
			{
				m_tStamp = tStamp;
			}
		}
	};

	class d_UGLIDCellStream : public d_DataObjStream<UGLID_CELL_T>
	{
	public:
		d_UGLIDCellStream();
		virtual ~d_UGLIDCellStream() override;
		void console(void *pConsole) override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport = false) override;

		bool clear(size_t nBuf);

	protected:
		uint32_t m_nBuf = 1000;
	};

}
#endif
