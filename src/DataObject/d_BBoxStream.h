// d_BBoxStream.h
// Created on: June 21, 2019
// Author: yankai

#ifndef OPENKAI_DATA_OBJECT_D_B_BOX_STREAM_H
#define OPENKAI_DATA_OBJECT_D_B_BOX_STREAM_H

#include "d_DataObjStream.h"
#include "../Base/macro.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	enum OBJ_TYPE
	{
		obj_unknown = 0,
		obj_bbox = 1,
		obj_tag = 2,
	};

	struct OBJ_CLASS
	{
		int16_t m_iClass = -1;
		int8_t m_prob = 0;
		string m_name = "";
	};

	struct BBOX_OBJ
	{
		void setType(OBJ_TYPE type)
		{
			m_type = type;
		}

		OBJ_TYPE getType(void) const
		{
			return m_type;
		}

		void setPos(const Vector3f &vP)
		{
			m_vPos = vP;
		}

		void setDim(const Vector3f &vD)
		{
			m_vDim = vD;
		}

		void addClass(int16_t iClass, const string &name = "", int8_t prob = 100)
		{
			for (OBJ_CLASS &objClass : m_vClass)
			{
				if (objClass.m_iClass == iClass)
				{
					objClass.m_name = name;
					objClass.m_prob = prob;
					return;
				}
			}

			m_vClass.emplace_back();
			OBJ_CLASS &objClass = m_vClass.back();
			objClass.m_iClass = iClass;
			objClass.m_name = name;
			objClass.m_prob = prob;
		}

		const OBJ_CLASS *getTopClass(void) const
		{
			IF_N(m_vClass.empty());

			const OBJ_CLASS *pTop = &m_vClass.front();
			for (const OBJ_CLASS &objClass : m_vClass)
			{
				if (objClass.m_prob > pTop->m_prob)
				{
					pTop = &objClass;
				}
			}

			return pTop;
		}

		int getTopClassID(void) const
		{
			const OBJ_CLASS *pC = getTopClass();
			OPENKAI_RETURN_IF_NULL(pC, -1);

			return pC->m_iClass;
		}

		const string &getTopClassName(void) const
		{
			const OBJ_CLASS *pC = getTopClass();
			if (pC)
			{
				return pC->m_name;
			}

			static const string emptyName;
			return emptyName;
		}

		int getTopClassProb(void) const
		{
			int prob = 0;
			for (const OBJ_CLASS &objClass : m_vClass)
			{
				prob = std::max(prob, static_cast<int>(objClass.m_prob));
			}

			return prob;
		}

		Vector4f getBB2D(void) const
		{
			if (m_type == obj_tag)
			{
				const float r = m_vDim.x();
				return Vector4f(m_vPos.x() - r, m_vPos.y() - r,
				                m_vPos.x() + r, m_vPos.y() + r);
			}
			return Vector4f(m_vPos.x(), m_vPos.y(),
			                m_vPos.x() + m_vDim.x(), m_vPos.y() + m_vDim.y());
		}

		bool bClass(int16_t iClass) const
		{
			for (const OBJ_CLASS &objClass : m_vClass)
			{
				if (objClass.m_iClass == iClass)
				{
					return true;
				}
			}

			return false;
		}

		void clear(void)
		{
			m_type = obj_unknown;
			m_vPos = Vector3f::Zero();
			m_vDim = Vector3f::Zero();
			m_vClass.clear();
			m_tStamp = 0;
		}

		OBJ_TYPE m_type = obj_unknown;
		// bbox: pixel top-left (x,y); tag: pixel center (x,y), heading in degrees (z).
		Vector3f m_vPos = Vector3f::Zero();
		// bbox: width,height,depth; tag: center-to-corner radius in x.
		Vector3f m_vDim = Vector3f::Zero();
		vector<OBJ_CLASS> m_vClass;
		uint64_t m_tStamp = 0;
	};

	class d_BBoxStream : public d_DataObjStream<BBOX_OBJ>
	{
	public:
		d_BBoxStream();
		virtual ~d_BBoxStream() override;

		bool loadConfig(void) override;
		bool saveConfig(bool bExport = false) override;

		bool clear(size_t nBuf);

		void setContainerDim(const Vector3f &vDim);
		Vector3f getContainerDim(void);

	protected:
		uint32_t m_nBuf = 1000;
		Vector3f m_vContainerDim = Vector3f::Zero(); // w,h,d, d=0 for 2D surface
	};

}
#endif
