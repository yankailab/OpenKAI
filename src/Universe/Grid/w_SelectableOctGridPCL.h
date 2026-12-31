#ifndef OPENKAI_UNIVERSE_GRID_W_SELECTABLE_OCT_GRID_PCL_H
#define OPENKAI_UNIVERSE_GRID_W_SELECTABLE_OCT_GRID_PCL_H

#include "w_OctreeGridPCL.h"

#include <array>
#include <cstddef>
#include <vector>
#include <cstdint>
#include <mutex>
#include <string>

namespace kai
{
	// Byte arrays avoid UUID alignment padding. IDs are always little-endian,
	// low word first, both in memory and on the wire.
	struct SELECTABLE_OCTGRID_CELL
	{
		void setID(const UUID128 &id)
		{
			for (unsigned i = 0; i < 16; ++i)
			{
				m_id[i] = static_cast<uint8_t>(id.m_uint64[i / 8] >> (8 * (i % 8)));
			}
		}

		UUID128 id() const
		{
			UUID128 result(0);
			for (unsigned i = 0; i < 16; ++i)
			{
				result.m_uint64[i / 8] |= static_cast<uint64_t>(m_id[i]) << (8 * (i % 8));
			}
			return result;
		}

		uint8_t m_id[16] = {};
		uint8_t m_vC[4] = {0, 0, 0, 255}; // RGBA8
	};

	static_assert(sizeof(SELECTABLE_OCTGRID_CELL) == 20, "Grid cells must occupy exactly 20 bytes");

	struct SELECTABLE_OCTGRID_HEADER
	{
		std::array<float, 3> m_vPorigin = {}; // root center, not its minimum corner
		std::array<float, 3> m_vRootCellSize = {1, 1, 1}; // full XYZ extents
		uint32_t m_nMaxLevel = 0;
		uint64_t m_tStamp = 0; // monotonic nanoseconds at publication, shared by all records
	};

	struct SELECTABLE_OCTGRID_CELLS
	{
		SELECTABLE_OCTGRID_HEADER m_header;
		// complete snapshot, including occupied ancestors
		std::vector<SELECTABLE_OCTGRID_CELL> m_vCell;
	};

	// Decode without converting the 128-bit ID to a floating-point number.
	// The ID uses the same path and depth fields as OCTGRID_CELL.
	inline bool octgridCellBox(const SELECTABLE_OCTGRID_HEADER &header, const UUID128 &id,
	                           std::array<float, 3> &center, std::array<float, 3> &size)
	{
		return octgridCellBox(header.m_vPorigin, header.m_vRootCellSize, header.m_nMaxLevel, id,
		                      center, size);
	}

	// Optional editor and viewer snapshots for a separately running point-cloud grid.
	class w_SelectableOctGridPCL : public w_ModuleBase
	{
	public:
		w_SelectableOctGridPCL();
		virtual ~w_SelectableOctGridPCL() override;

		bool loadConfig(void) override;
		bool link(InstanceMgr *pM) override;
		bool start(void) override;
		void stop(void) override;
		bool check(void) override;
		void jsonCmd(const json &request, void *pJSONBase) override;

		// Persist editor settings and the linked grid's configuration/selection.
		bool saveConfig(bool bExport) override;

		// Cell snapshots are the editor's only stream output.
		virtual int get(SELECTABLE_OCTGRID_CELLS *pOut, uint64_t tExpire = 0,
		                size_t nMaxCells = SIZE_MAX);

	protected:
		// Called with the linked grid's m_gridMutex held.
		virtual void updateDrawAssets(void);

	private:
		// Called with the linked grid's m_gridMutex held.
		bool saveConfigLocked(bool bExport);
		bool applyGridConfig(const json &request, string &error);
		bool applyCellSelection(const json &request, string &error);
		json gridRootJSON(void) const;
		json gridConfigJSON(void) const;
		json cellSelectionJSON(void);
		SELECTABLE_OCTGRID_HEADER gridHeader(void) const;
		void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_SelectableOctGridPCL *>(pInstance))->update();
			return nullptr;
		}

	protected:
		w_OctreeGridPCL *m_pOGPCL = nullptr; // backend must outlive this editor's worker

		// Compact published snapshot; viewers construct the geometry.
		int m_nMaxCells = 8333;
		SELECTABLE_OCTGRID_CELLS m_cells;
		vector<SELECTABLE_OCTGRID_CELL> m_buildCells;

		// Publish cells only when their point count exceeds this threshold
		// (1 requires at least 2 points).
		int m_nPminBuild = 1;
		Vector4f m_vColCellOcc = {1, 1, 1, 1};
		bool m_bColCellOcc = false;

		// Acquire the linked grid's m_gridMutex first when both locks are needed.
		std::mutex m_cellsMutex;
	};

}
#endif
