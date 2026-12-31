#ifndef OPENKAI_UNIVERSE_GRID_W_OCTREE_GRID_BASE_H
#define OPENKAI_UNIVERSE_GRID_W_OCTREE_GRID_BASE_H

#include "../../Base/w_ModuleBase.h"
#include "../../Primitive/UUID128.h"
#include "../../Base/macro.h"

#include <array>
#include <cmath>
#include <cstdint>

constexpr int kOctants = 8;

namespace kai
{
	constexpr int kOctGridMaxLevel = 40;
	constexpr unsigned kOctGridDepthBits = 6;

	// IDs describe spatial cells independently of the payload stored in them.
	constexpr unsigned octgridCellDepth(const UUID128 &id)
	{
		return id.m_uint64[0] & ((1u << kOctGridDepthBits) - 1);
	}

	bool octgridValidCellID(const UUID128 &id, int maxLevel = kOctGridMaxLevel);
	unsigned octgridCellChild(const UUID128 &id, unsigned level);
	bool octgridChildID(const UUID128 &parent, uint8_t child, UUID128 &id);
	bool octgridCellBox(const std::array<float, 3> &origin, const std::array<float, 3> &rootSize,
	                    int maxLevel, const UUID128 &id, std::array<float, 3> &center,
	                    std::array<float, 3> &size);

	template <typename T>
	struct OCTGRID_CELL
	{
		// Child index: 4bX+2bY+bZ; each bit is 0 for the negative half, 1 for positive.

		OCTGRID_CELL *addChild(uint8_t iC)
		{
			IF_N(iC >= kOctants);

			OCTGRID_CELL *pC = m_pChild[iC];
			OPENKAI_RETURN_IF(pC, pC);

			UUID128 id;
			IF_N(!octgridChildID(m_id, iC, id));
			pC = new OCTGRID_CELL();
			pC->m_id = id;
			pC->m_pParent = this;
			m_pChild[iC] = pC;

			return pC;
		}

		OCTGRID_CELL *getChild(uint8_t iC)
		{
			IF_N(iC >= kOctants);

			return m_pChild[iC];
		}

		void deleteChild(uint8_t iC)
		{
			IF_(iC >= kOctants);

			OCTGRID_CELL *pC = m_pChild[iC];
			NULL_(pC);

			pC->release();
			delete pC;
			m_pChild[iC] = nullptr;
		}

		int getLevel(void) const
		{
			return octgridCellDepth(m_id);
		}

		T *addT(void)
		{
			if (m_pT == nullptr)
			{
				m_pT = new T();
			}

			return m_pT;
		}

		T *getT(void)
		{
			return m_pT;
		}

		const T *getT(void) const
		{
			return m_pT;
		}

		// Clear payload and descendants while preserving this cell's identity and parent.
		void release(void)
		{
			DEL(m_pT);

			for (int i = 0; i < kOctants; i++)
			{
				OCTGRID_CELL *pC = m_pChild[i];
				IF_CONT(pC == nullptr);

				pC->release();
				delete pC;
				m_pChild[i] = nullptr;
			}
		}

		// 128-bit cell ID, from MSB to LSB:
		// [127:126] two reserved bits, zero
		// [125:6] forty three-bit child indices, starting at bits 125:123
		// and ending at bits 8:6. Unused path segments are zero.
		// [5:0] six-bit depth (0 = root, 40 = deepest)
		UUID128 m_id = 0;
		T *m_pT = nullptr;
		OCTGRID_CELL *m_pParent = nullptr;
		OCTGRID_CELL *m_pChild[kOctants] = {};
	};

	// Grid geometry and typed cell traversal; subclasses own their payloads and roots.
	class w_OctreeGridBase : public w_ModuleBase
	{
	public:
		w_OctreeGridBase();
		virtual ~w_OctreeGridBase() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

		// Look up structural cells, including cells without a payload. pRoot is level 0.
		template <typename T>
		OCTGRID_CELL<T> *getCell(OCTGRID_CELL<T> *pRoot, const UUID128 &id) const;

		template <typename T>
		OCTGRID_CELL<T> *getCell(OCTGRID_CELL<T> *pRoot, const Vector3f &position,
		                         int maxLevel = -1) const;

	protected:
		virtual void updateOctree(void);

		// Visit root through target, optionally creating nodes.
		// Payload policy stays in the visitor.
		template <typename T, typename Visitor>
		OCTGRID_CELL<T> *visitCells(OCTGRID_CELL<T> *pRoot, const Vector3f &position,
			int maxLevel, bool add, Visitor visit) const;

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_OctreeGridBase *>(pInstance))->update();
			return nullptr;
		}

	protected:
		Vector3f m_vPorigin = Vector3f::Zero(); // root center in local coordinates
		Vector3f m_vRootCellSize = {10, 10, 10}; // full root XYZ extents in meters
		int m_nMaxLevel = 4;
	};

	template <typename T>
	OCTGRID_CELL<T> *w_OctreeGridBase::getCell(OCTGRID_CELL<T> *pRoot, const UUID128 &id) const
	{
		IF_N(!octgridValidCellID(id, m_nMaxLevel));
		OCTGRID_CELL<T> *pCell = pRoot;
		const unsigned depth = octgridCellDepth(id);
		for (unsigned level = 0; pCell && level < depth; ++level)
		{
			pCell = pCell->getChild(octgridCellChild(id, level));
		}
		IF_N(!pCell || pCell->m_id.m_uint64[0] != id.m_uint64[0] ||
		     pCell->m_id.m_uint64[1] != id.m_uint64[1]);
		return pCell;
	}

	template <typename T>
	OCTGRID_CELL<T> *w_OctreeGridBase::getCell(OCTGRID_CELL<T> *pRoot, const Vector3f &position,
	                                           int maxLevel) const
	{
		return visitCells(pRoot, position, maxLevel, false,
		                  [](OCTGRID_CELL<T> *)
		                  {
			                  return true;
		                  });
	}

	template <typename T, typename Visitor>
	OCTGRID_CELL<T> *w_OctreeGridBase::visitCells(OCTGRID_CELL<T> *pRoot, const Vector3f &position,
	    int maxLevel, bool add, Visitor visit) const
	{
		NULL_N(pRoot);
		const float *point = position.data();
		const float *origin = m_vPorigin.data();
		const float *rootSize = m_vRootCellSize.data();
		float center[3];
		float size[3];
		for (unsigned axis = 0; axis < 3; ++axis)
		{
			IF_N(!std::isfinite(point[axis]) ||
			     std::fabs(point[axis] - origin[axis]) > rootSize[axis] * 0.5f);
			center[axis] = origin[axis];
			size[axis] = rootSize[axis];
		}

		if (maxLevel < 0 || maxLevel > m_nMaxLevel)
		{
			maxLevel = m_nMaxLevel;
		}

		OCTGRID_CELL<T> *cell = pRoot;
		for (int level = 0; level <= maxLevel; ++level)
		{
			IF_N(!visit(cell));
			OPENKAI_RETURN_IF(level == maxLevel, cell);
			const uint8_t child = (point[0] >= center[0] ? 4 : 0) |
			                      (point[1] >= center[1] ? 2 : 0) | (point[2] >= center[2] ? 1 : 0);
			cell = add ? cell->addChild(child) : cell->getChild(child);
			NULL_N(cell);
			for (unsigned axis = 0; axis < 3; ++axis)
			{
				center[axis] += size[axis] * ((child & (4 >> axis)) ? 0.25f : -0.25f);
				size[axis] *= 0.5f;
			}
		}

		return nullptr;
	}

}

#endif
