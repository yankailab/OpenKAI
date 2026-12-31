// d_DataObjStream.cpp
// Created on: Oct 9, 2026
// Author: yankai

#include "d_DataObjStream.h"
#include "d_BBoxStream.h"
#include "d_BytePacketStream.h"
#include "d_CANFrameStream.h"
#include "d_RadarObjStream.h"
#include "d_UGLIDCellStream.h"
#include "d_PCLStream.h"

namespace kai
{

	template <class T>
	d_DataObjStream<T>::d_DataObjStream() = default;

	template <class T>
	d_DataObjStream<T>::~d_DataObjStream() = default;

	template <class T>
	void d_DataObjStream<T>::add(const vector<T> &vSrc, uint64_t tStamp)
	{
		IF_(vSrc.empty());

		std::unique_lock lock(m_sMutex);
		IF_(m_vElement.empty());

		for (const T &element : vSrc)
		{
			m_vElement[m_iBset] = element;
			if (++m_iBset == m_vElement.size())
			{
				m_iBset = 0;
			}
		}

		updateTstamp(tStamp);
	}

	template <class T>
	uint64_t d_DataObjStream<T>::get(vector<T> &vDest, uint64_t tStampFrom)
	{
		std::shared_lock lock(m_sMutex);

		vDest.clear();
		const size_t nElement = m_vElement.size();
		vDest.reserve(nElement);

		{
			size_t count = 0;
			for (size_t iElement = m_iBset; count < nElement; ++count)
			{
				const T &element = m_vElement[iElement];
				if (element.m_tStamp > tStampFrom)
				{
					vDest.push_back(element);
				}

				if (++iElement == nElement)
				{
					iElement = 0;
				}
			}
		}

		return getTstamp();
	}

	// Keep template definitions here; instantiate each supported element type.
	template class d_DataObjStream<BBOX_OBJ>;
	template class d_DataObjStream<BYTE_PACKET>;
	template class d_DataObjStream<CAN_FRAME>;
	template class d_DataObjStream<RADAR_OBJ>;
	template class d_DataObjStream<UGLID_CELL_T>;
	template class d_DataObjStream<GEOMETRY_POINT>;

}
