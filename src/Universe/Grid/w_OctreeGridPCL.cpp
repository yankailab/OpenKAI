#include "w_OctreeGridPCL.h"

#include <cmath>

namespace kai
{
	namespace
	{
		static void updatePCLCell(OCTGRID_CELL_PCL *pCell, const GEOMETRY_POINT &point,
		                          uint64_t tNow)
		{
			NULL_(pCell);

			// This is the innermost loop for every point at every octree level.
			// Evaluate the three-channel mean directly: Eigen expressions here
			// dominate dense-cloud builds without compiler optimization.
			float *color = pCell->m_vC.data();
			const float *sample = point.m_vC.data();
			if (pCell->m_nP <= 0)
			{
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					color[axis] = sample[axis];
				}
			}
			else
			{
				const float count = static_cast<float>(pCell->m_nP);
				const float nextCount = static_cast<float>(pCell->m_nP + 1);
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					color[axis] = (color[axis] * count + sample[axis]) / nextCount;
				}
			}
			color[3] = 1.f;

			pCell->m_nP++;
			pCell->m_tStamp = tNow;
		}

		static bool bHasChild(OCTGRID_CELL<OCTGRID_CELL_PCL> *pCell)
		{
			NULL_F(pCell);

			for (int i = 0; i < kOctants; i++)
			{
				OPENKAI_RETURN_IF(pCell->getChild(i), true);
			}

			return false;
		}

		static bool bKeepCell(OCTGRID_CELL<OCTGRID_CELL_PCL> *pCell, uint64_t tExpire)
		{
			NULL_F(pCell);

			for (int i = 0; i < kOctants; i++)
			{
				OCTGRID_CELL<OCTGRID_CELL_PCL> *pChild = pCell->getChild(i);
				IF_CONT(!pChild);

				if (!bKeepCell(pChild, tExpire))
				{
					pCell->deleteChild(i);
				}
			}

			OCTGRID_CELL_PCL *pT = pCell->getT();
			if (pT && bExpired(pT->m_tStamp, tExpire))
			{
				DEL(pCell->m_pT);
			}

			OPENKAI_RETURN_IF(pCell->getT(), true);
			return bHasChild(pCell);
		}

		void updateFilters(OCTGRID_CELL<OCTGRID_CELL_PCL> *cell, bool bReset,
		                   const int &medianWindow, const int &averageWindow)
		{
			if (!cell)
			{
				return;
			}
			if (auto *pPcl = cell->getT())
			{
				if (bReset)
				{
					pPcl->m_filMed.init(medianWindow);
					pPcl->m_filAvr.init(averageWindow);
				}
				pPcl->m_nPfiltered =
				    static_cast<int>(pPcl->m_filAvr.update(pPcl->m_filMed.update(pPcl->m_nP)));
			}
			for (int i = 0; i < kOctants; ++i)
			{
				updateFilters(cell->getChild(i), bReset, medianWindow, averageWindow);
			}
		}

		bool addPointToCell(OCTGRID_CELL<OCTGRID_CELL_PCL> *cell, bool bAdd,
		                    const GEOMETRY_POINT &gP, const uint64_t &tNow, const int &medianWindow,
		                    const int &averageWindow)
		{
			OCTGRID_CELL_PCL *pPcl = cell->getT();
			if (!pPcl && bAdd)
			{
				pPcl = cell->addT();
				pPcl->m_filMed.init(medianWindow);
				pPcl->m_filAvr.init(averageWindow);
			}
			if (!pPcl)
			{
				return false;
			}
			updatePCLCell(pPcl, gP, tNow);
			return true;
		}
	}

	w_OctreeGridPCL::w_OctreeGridPCL()
	{
	}

	w_OctreeGridPCL::~w_OctreeGridPCL()
	{
		if (m_pT)
		{
			m_pT->join();
		}
		if (m_pCell)
		{
			m_pCell->release();
			delete m_pCell;
		}
	}

	static int hex(char digit)
	{
		if (digit >= '0' && digit <= '9')
		{
			return digit - '0';
		}
		if (digit >= 'a' && digit <= 'f')
		{
			return digit - 'a' + 10;
		}
		if (digit >= 'A' && digit <= 'F')
		{
			return digit - 'A' + 10;
		}
		return -1;
	}

	bool w_OctreeGridPCL::loadConfig(void)
	{
		IF_F(!this->w_OctreeGridBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "dTexpireCell", m_dTexpireCell);
		jKv(config, "dTexpirePCL", m_dTexpirePCL);
		jKv(config, "nWfilMed", m_nWfilMed);
		jKv(config, "nWfilAvr", m_nWfilAvr);
		m_nWfilMed = std::max(1, m_nWfilMed);
		m_nWfilAvr = std::max(1, m_nWfilAvr);
		jKv(config, "d_PCLFrameVectorIn", m_vPCLFramesIn);

		m_vSelectedCells.clear();
		const json *ids = jK(config, "vSelectedCells");
		if (ids)
		{
			IF_Le_F(!ids->is_array(), "Invalid vSelectedCells");
			vector<UUID128> selected;
			selected.reserve(ids->size());
			for (const auto &value : *ids)
			{
				UUID128 id;
				IF_Le_F(!readSelectionID(value, id) || !octgridValidCellID(id, m_nMaxLevel),
				        "Invalid selected cell ID in config");
				selected.push_back(id);
			}
			m_vSelectedCells.swap(selected);
		}

		resetPointInputs();

		if (m_pCell)
		{
			m_pCell->release();
			delete m_pCell;
			m_pCell = nullptr;
		}
		m_pCell = new OCTGRID_CELL<OCTGRID_CELL_PCL>();
		NULL_F(m_pCell);

		return true;
	}

	bool w_OctreeGridPCL::saveConfig(bool bExport)
	{
		std::lock_guard<std::mutex> gridLock(m_gridMutex);
		return saveConfigLocked(bExport);
	}

	bool w_OctreeGridPCL::link(InstanceMgr *pM)
	{
		IF_F(!this->w_OctreeGridBase::link(pM));
		m_vPointInputs.clear();
		m_vPointInputs.reserve(m_vPCLFramesIn.size());
		for (const string &name : m_vPCLFramesIn)
		{
			auto *pFramein =
			    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
			IF_Le_F(!pFramein, "Grid input is not a d_PCLFrame: " + name);

			m_vPointInputs.push_back({pFramein, 0});
		}

		return true;
	}

	bool w_OctreeGridPCL::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_OctreeGridPCL::check(void)
	{
		return this->w_OctreeGridBase::check();
	}

	vector<UUID128> w_OctreeGridPCL::getSelectedCells(void)
	{
		std::lock_guard<std::mutex> gridLock(m_gridMutex);
		return m_vSelectedCells;
	}

	bool w_OctreeGridPCL::bSelectedOccupied(float threshold)
	{
		std::lock_guard<std::mutex> gridLock(m_gridMutex);
		const uint64_t now = getTns();
		const uint64_t expire =
		    m_dTexpireCell > 0 && now > m_dTexpireCell ? now - m_dTexpireCell : 0;
		for (const auto &id : m_vSelectedCells)
		{
			const auto *cell = getCell(id);
			const auto *pPcl = cell ? cell->getT() : nullptr;
			if (pPcl && pPcl->m_nPfiltered > 0 && pPcl->m_tStamp > 0 &&
			    !bExpired(pPcl->m_tStamp, expire) && pPcl->m_nPfiltered > threshold)
			{
				return true;
			}
		}
		return false;
	}

	OCTGRID_CELL<OCTGRID_CELL_PCL> *w_OctreeGridPCL::addCellPoint(
	    const GEOMETRY_POINT &gP, const uint64_t &tNow, int nMaxLevTo, bool bAdd)
	{
		return visitCells(m_pCell, gP.m_vP, nMaxLevTo, bAdd,
		                  [&bAdd, this, &gP, &tNow](OCTGRID_CELL<OCTGRID_CELL_PCL> *cell)
		                  {
			                  return addPointToCell(cell, bAdd, gP, tNow, m_nWfilMed,
			                                        m_nWfilAvr);
		                  });
	}

	OCTGRID_CELL<OCTGRID_CELL_PCL> *w_OctreeGridPCL::getCell(const Vector3f &vP, int nMaxLevTo)
	{
		return w_OctreeGridBase::getCell(m_pCell, vP, nMaxLevTo);
	}

	OCTGRID_CELL<OCTGRID_CELL_PCL> *w_OctreeGridPCL::getCell(const UUID128 &id)
	{
		return w_OctreeGridBase::getCell(m_pCell, id);
	}

	void w_OctreeGridPCL::updateGrid(void)
	{
		IF_(!check());

		updatePoint();
		deleteExpiredCells();
		updatePointFilters();
	}

	void w_OctreeGridPCL::updatePoint(void)
	{
		IF_(!check());
		NULL_(m_pCell);

		const uint64_t tNow = getTns();
		uint64_t tExpire = 0;
		if (m_dTexpirePCL > 0)
		{
			tExpire = (tNow > m_dTexpirePCL) ? tNow - m_dTexpirePCL : 0;
		}

		for (PointInput &input : m_vPointInputs)
		{
			if (input.m_pFramein->getTstamp() == input.m_tStamp)
			{
				continue;
			}
			const uint64_t stamp = input.m_pFramein->get(m_vInputPoints, tExpire);
			if (stamp == input.m_tStamp)
			{
				continue;
			}
			input.m_tStamp = stamp;

			for (const GEOMETRY_POINT &point : m_vInputPoints)
			{
				const float *position = point.m_vP.data();
				if (!std::isfinite(position[0]) ||
					!std::isfinite(position[1]) || !std::isfinite(position[2]))
				{
					continue;
				}

				addCellPoint(point, tNow, m_nMaxLevel, true);
			}
		}
	}

	void w_OctreeGridPCL::deleteExpiredCells(void)
	{
		IF_(!m_pCell);
		IF_(m_dTexpireCell == 0);

		uint64_t tExpire = 0;
		if (m_dTexpireCell > 0)
		{
			const uint64_t tNow = getTns();
			tExpire = (tNow > m_dTexpireCell) ? tNow - m_dTexpireCell : 0;
		}

		bKeepCell(m_pCell, tExpire);
	}

	void w_OctreeGridPCL::updatePointFilters(bool bReset)
	{
		updateFilters(m_pCell, bReset, m_nWfilMed, m_nWfilAvr);
	}

	void w_OctreeGridPCL::resetPointInputs(void)
	{
		for (PointInput &input : m_vPointInputs)
		{
			input.m_tStamp = 0;
		}
	}

	bool w_OctreeGridPCL::saveConfigLocked(bool bExport)
	{
		IF_F(!w_OctreeGridBase::saveConfig(false));

		json &config = *m_pJ;
		config["dTexpireCell"] = m_dTexpireCell;
		config["dTexpirePCL"] = m_dTexpirePCL;
		config["nWfilMed"] = m_nWfilMed;
		config["nWfilAvr"] = m_nWfilAvr;
		config["d_PCLFrameVectorIn"] = m_vPCLFramesIn;
		config["vSelectedCells"] = selectedCellIDsJSON();
		config.erase("nP");
		config.erase("vGeometryBase");

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	json w_OctreeGridPCL::selectedCellIDsJSON(void) const
	{
		json ids = json::array();
		for (const auto &id : m_vSelectedCells)
		{
			ids.push_back(writeSelectionID(id));
		}
		return ids;
	}

	bool w_OctreeGridPCL::readSelectionID(const json &node, UUID128 &id)
	{
		IF_F(!node.is_string());
		const auto &text = node.get_ref<const string &>();
		IF_F(text.size() != 32);
		id = UUID128(0);
		for (size_t i = 0; i < 16; ++i)
		{
			const int high = hex(text[i * 2]);
			const int low = hex(text[i * 2 + 1]);
			IF_F(high < 0 || low < 0);
			id.m_uint64[i / 8] |= static_cast<uint64_t>(high * 16 + low) << (8 * (i % 8));
		}
		return true;
	}

	string w_OctreeGridPCL::writeSelectionID(const UUID128 &id)
	{
		static constexpr char kHexDigits[] = "0123456789abcdef";
		string result(32, '0');
		for (size_t i = 0; i < 16; ++i)
		{
			const uint8_t byte = static_cast<uint8_t>(id.m_uint64[i / 8] >> (8 * (i % 8)));
			result[i * 2] = kHexDigits[byte >> 4];
			result[i * 2 + 1] = kHexDigits[byte & 15];
		}
		return result;
	}

	void w_OctreeGridPCL::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			std::lock_guard<std::mutex> gridLock(m_gridMutex);
			updateGrid();
		}
	}

}
