// d_DataObjBase.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_DATA_OBJ_BASE_H
#define OPENKAI_DATA_OBJECT_D_DATA_OBJ_BASE_H

#include "../Base/Base.h"

#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <cstdint>

namespace kai
{
	class d_DataObjBase : public Base
	{
	public:
		d_DataObjBase();
		virtual ~d_DataObjBase() override;

		void updateTstamp(uint64_t tStamp = 0);
		uint64_t getTstamp(void);

	protected:
		// m_tStamp the last time this data object is updated, not for each of its element.
		std::atomic<uint64_t> m_tStamp{0};
	};

}
#endif
