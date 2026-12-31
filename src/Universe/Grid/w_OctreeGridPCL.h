#ifndef OPENKAI_UNIVERSE_GRID_W_OCTREE_GRID_PCL_H
#define OPENKAI_UNIVERSE_GRID_W_OCTREE_GRID_PCL_H

#include <mutex>

#include "../../DataObject/d_PCLFrame.h"
#include "../../Filter/Median.h"
#include "../../Filter/Average.h"
#include "w_OctreeGridBase.h"

#include <cstdint>
#include <string>
#include <vector>

namespace kai
{
	struct OCTGRID_CELL_PCL
	{
		void clear(void)
		{
			m_nP = 0;
			m_nPfiltered = 0;
			m_filMed.reset();
			m_filAvr.reset();
			m_vC.setConstant(1);
			m_tStamp = 0;
		}

		int m_nP = 0;
		int m_nPfiltered = 0;
		Median<int> m_filMed;
		Average<int64_t> m_filAvr; // Sum counts without overflowing int.
		Vector4f m_vC = {1, 1, 1, 1}; // default color
		uint64_t m_tStamp = 0; // last updated time stamp
	};

	class w_OctreeGridPCL : public w_OctreeGridBase
	{
		friend class w_SelectableOctGridPCL;

	public:
		w_OctreeGridPCL();
		virtual ~w_OctreeGridPCL() override;

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual bool check(void) override;

		// Selection belongs to the runtime grid, independently of any editor/viewer.
		virtual vector<UUID128> getSelectedCells(void);
		virtual bool bSelectedOccupied(float threshold);

		// Return the spatial cell; point data is accessed through getT().
		using w_OctreeGridBase::getCell;
		virtual OCTGRID_CELL<OCTGRID_CELL_PCL> *addCellPoint(
		    const GEOMETRY_POINT &gP, const uint64_t &tNow, int nMaxLevTo = -1, bool bAdd = true);
		virtual OCTGRID_CELL<OCTGRID_CELL_PCL> *getCell(const Vector3f &vP, int nMaxLevTo = -1);
		virtual OCTGRID_CELL<OCTGRID_CELL_PCL> *getCell(const UUID128 &id);

	protected:
		// The update loop holds m_gridMutex across calculations and derived work.
		virtual void updateGrid(void);
		virtual void updatePoint(void);
		virtual void deleteExpiredCells(void);
		// Reset histories when applying new windows, seeding them from current counts.
		virtual void updatePointFilters(bool bReset = false);
		void resetPointInputs(void);

		// Caller holds m_gridMutex. Used by the editor's coherent Apply/Save operations.
		bool saveConfigLocked(bool bExport);
		json selectedCellIDsJSON(void) const;
		static bool readSelectionID(const json &node, UUID128 &id);
		static string writeSelectionID(const UUID128 &id);

	private:
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_OctreeGridPCL *>(pInstance))->update();
			return nullptr;
		}

	protected:
		// data
		OCTGRID_CELL<OCTGRID_CELL_PCL> *m_pCell = nullptr; // root cell
		uint64_t m_dTexpireCell = 0; // remove cell if no point is coming by this duration
		int m_nWfilMed = 1; // median window in grid updates, 1 passes input through
		int m_nWfilAvr = 1; // average window in grid updates, 1 passes input through

		struct PointInput
		{
			d_PCLFrame *m_pFramein = nullptr;
			uint64_t m_tStamp = 0;
		};

		vector<string> m_vPCLFramesIn;
		vector<PointInput> m_vPointInputs;
		vector<GEOMETRY_POINT> m_vInputPoints;
		uint64_t m_dTexpirePCL = 0;

		// Serializes point updates, selection access and editor root/config changes.
		std::mutex m_gridMutex;
		vector<UUID128> m_vSelectedCells;
	};

}
#endif
