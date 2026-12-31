// d_DataObjStream.h
// Created on: Oct 9, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_DATA_OBJ_STREAM_H
#define OPENKAI_DATA_OBJECT_D_DATA_OBJ_STREAM_H

#include "d_DataObjBase.h"

#include <cstddef>
#include <cstdint>
#include <shared_mutex>
#include <vector>

namespace kai
{

	template <class T>
	class d_DataObjStream : public d_DataObjBase
	{
	public:
		d_DataObjStream();
		virtual ~d_DataObjStream() override;

		// Producers own each element's m_tStamp; tStamp updates only this stream.
		void add(const vector<T> &vSrc, uint64_t tStamp = 0);

		// Copy retained elements in arrival order, strictly newer than tStampFrom.
		// The returned timestamp belongs to the stream, not the element cursor.
		uint64_t get(vector<T> &vDest, uint64_t tStampFrom = 0);

	protected:
		vector<T> m_vElement;
		size_t m_iBset = 0; // next element slot to write
		std::shared_mutex m_sMutex;
	};

}
#endif
