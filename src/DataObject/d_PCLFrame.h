// d_PCLFrame.h
// Created on: Sep 28, 2026
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_PCL_FRAME_H
#define OPENKAI_DATA_OBJECT_D_PCL_FRAME_H

#include "d_PCLStream.h"

#include <cstdint>
#include <vector>

namespace kai
{
	class d_PCLFrame : public d_PCLStream
	{
	public:
		// Replace the whole frame and match capacity to its size; use set or add exclusively.
		void set(const vector<GEOMETRY_POINT> &src, uint64_t tStamp = 0);
		// Copy all slots in storage order, including unused/invalid points in a stream buffer.
		uint64_t get(vector<GEOMETRY_POINT> &dest);
		using d_PCLStream::get;
	};

}
#endif
