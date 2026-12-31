#include "w_SelectableOctGridPCL.h"
#include "../../Protocol/w_JSONBase.h"

#include <algorithm>
#include <charconv>
#include <cmath>

namespace kai
{
	namespace
	{
		struct DecimalDigit
		{
			bool operator()(char ch) const
			{
				return ch >= '0' && ch <= '9';
			}
		};

		struct CellIDLess
		{
			bool operator()(const UUID128 &left, const UUID128 &right) const
			{
				if (left.m_uint64[1] != right.m_uint64[1])
				{
					return left.m_uint64[1] < right.m_uint64[1];
				}
				return left.m_uint64[0] < right.m_uint64[0];
			}
		};

		template <typename T>
		static bool readConfigInteger(const json *pJ, T &value)
		{
			IF_F(!pJ || !pJ->is_string());
			const auto &text = pJ->get_ref<const string &>();
			IF_F(text.empty() || !std::all_of(text.begin(), text.end(), DecimalDigit{}));
			const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
			return result.ec == std::errc() && result.ptr == text.data() + text.size();
		}

		static bool readSelectionVector(const json *pJ, Vector3f &selection)
		{
			IF_F(!pJ || !pJ->is_array() || pJ->size() != 3);
			const json &config = *pJ;
			for (size_t i = 0; i < 3; ++i)
			{
				IF_F(!config[i].is_string());
				const auto &text = config[i].get_ref<const string &>();
				// Parse the browser's ASCII numbers independently of the process locale.
				const auto result =
				    std::from_chars(text.data(), text.data() + text.size(), selection[i]);
				IF_F(result.ec != std::errc() || result.ptr != text.data() + text.size() ||
				     !std::isfinite(selection[i]));
			}
			return true;
		}

		struct Region
		{
			std::array<double, 3> m_min;
			std::array<double, 3> m_max;
		};

		static void visit(size_t &nodes, const SELECTABLE_OCTGRID_HEADER &newHeader,
			vector<UUID128> &selected, UUID128 id, const std::array<double, 3> &center,
			const std::array<double, 3> &size, const vector<Region> &candidates)
		{
			++nodes;
			double covered = 0;
			vector<Region> intersecting;
			for (const auto &region : candidates)
			{
				double overlap = 1;
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					overlap *= std::max(
					    0., std::min(center[axis] + size[axis] * .5, region.m_max[axis]) -
					            std::max(center[axis] - size[axis] * .5, region.m_min[axis]));
				}
				if (overlap > 0)
				{
					covered += overlap;
					intersecting.push_back(region);
				}
			}
			if (covered == 0)
			{
				return;
			}
			const unsigned depth = octgridCellDepth(id);
			if (covered >= size[0] * size[1] * size[2] * (1 - 1e-12) ||
			    depth >= newHeader.m_nMaxLevel || nodes >= 100000)
			{
				selected.push_back(id);
				return;
			}
			for (unsigned child = 0; child < kOctants; ++child)
			{
				UUID128 childID;
				if (!octgridChildID(id, child, childID))
				{
					continue;
				}
				std::array<double, 3> childCenter;
				std::array<double, 3> childSize;
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					childCenter[axis] =
					    center[axis] + size[axis] * ((child & (4 >> axis)) ? .25 : -.25);
					childSize[axis] = size[axis] * .5;
				}
				visit(nodes, newHeader, selected, childID, childCenter, childSize, intersecting);
			}
		}

		// Match the viewer's volume-preserving selection remap. Disjoint/nested
		// octree regions are deduplicated before testing their union for coverage.
		static vector<UUID128> remapSelectedCells(const SELECTABLE_OCTGRID_HEADER &oldHeader,
		    const SELECTABLE_OCTGRID_HEADER &newHeader, vector<UUID128> ids)
		{
			vector<Region> regions;
			// Numeric ID order puts each parent before its descendants.
			std::sort(ids.begin(), ids.end(), CellIDLess{});
			UUID128 previous(0);
			bool havePrevious = false;
			for (const auto &id : ids)
			{
				const unsigned depth = octgridCellDepth(id);
				const unsigned previousDepth = octgridCellDepth(previous);
				bool covered = havePrevious && previousDepth <= depth;
				for (unsigned level = 0; covered && level < previousDepth; ++level)
				{
					covered = octgridCellChild(previous, level) == octgridCellChild(id, level);
				}
				if (covered)
				{
					continue;
				}
				previous = id;
				havePrevious = true;
				std::array<double, 3> center;
				std::array<double, 3> size;
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					center[axis] = oldHeader.m_vPorigin[axis];
					size[axis] = oldHeader.m_vRootCellSize[axis];
				}
				for (unsigned level = 0; level < depth; ++level)
				{
					for (unsigned axis = 0; axis < 3; ++axis)
					{
						center[axis] +=
						    size[axis] * ((octgridCellChild(id, level) & (4 >> axis)) ? .25 : -.25);
						size[axis] *= .5;
					}
				}
				Region region;
				for (unsigned axis = 0; axis < 3; ++axis)
				{
					region.m_min[axis] = center[axis] - size[axis] * .5;
					region.m_max[axis] = center[axis] + size[axis] * .5;
				}
				regions.push_back(region);
			}

			vector<UUID128> selected;
			size_t nodes = 0;
			visit(nodes, newHeader, selected, UUID128(0),
			      {newHeader.m_vPorigin[0], newHeader.m_vPorigin[1], newHeader.m_vPorigin[2]},
			      {newHeader.m_vRootCellSize[0], newHeader.m_vRootCellSize[1],
			       newHeader.m_vRootCellSize[2]},
			      regions);
			return selected;
		}

		static void addCellsRecursive(OCTGRID_CELL<OCTGRID_CELL_PCL> *pCell,
		                              int nPmin,
		                              vector<SELECTABLE_OCTGRID_CELL> &out,
		                              size_t limit,
		                              const Vector4f *pColor)
		{
			if (!pCell || out.size() >= limit)
			{
				return;
			}
			const auto *pT = pCell->getT();
			if (pT && pT->m_nPfiltered > nPmin && pT->m_tStamp > 0)
			{
				SELECTABLE_OCTGRID_CELL cell;
				cell.setID(pCell->m_id);
				Vector4f color = pColor ? *pColor : pT->m_vC;
				if (!pColor)
				{
					color.w() = 0.5f; // Preserve the temporary viewer alpha override.
				}
				const float rgba[] = {color.x(), color.y(), color.z(), color.w()};
				for (int i = 0; i < 4; ++i)
				{
					cell.m_vC[i] = static_cast<uint8_t>(
					    std::clamp(std::isfinite(rgba[i]) ? rgba[i] : 1.f, 0.f, 1.f) * 255.f +
					    0.5f);
				}
				out.push_back(cell);
			}
			for (int i = 0; i < kOctants && out.size() < limit; ++i)
			{
				addCellsRecursive(pCell->getChild(i), nPmin, out, limit, pColor);
			}
		}
	}

	w_SelectableOctGridPCL::w_SelectableOctGridPCL()
	{
	}

	w_SelectableOctGridPCL::~w_SelectableOctGridPCL()
	{
		stop();
	}

	bool w_SelectableOctGridPCL::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		IF_Le_F(config.contains("nMaxLines"), "Use nMaxCells for grid publication limits");
		jKv(config, "nMaxCells", m_nMaxCells);
		m_bColCellOcc = jKv<float>(config, "vColCellOcc", m_vColCellOcc);

		IF_Le_F(m_nMaxCells < 0, "Invalid grid cell limit");

		jKv(config, "nPminBuild", m_nPminBuild);
		IF_Le_F(m_nPminBuild < 0, "Invalid grid point threshold");
		m_cells.m_vCell.clear();
		m_buildCells.clear();
		m_cells.m_header = {};
		m_pOGPCL = nullptr;

		return true;
	}

	bool w_SelectableOctGridPCL::link(InstanceMgr *pM)
	{
		IF_F(!w_ModuleBase::link(pM));
		string name;
		jKv(*m_pJ, "w_OctreeGridPCL", name);
		m_pOGPCL = dynamic_cast<w_OctreeGridPCL *>(static_cast<Base *>(pM->findModule(name)));
		IF_Le_F(!m_pOGPCL, "w_OctreeGridPCL not found: " + name);
		std::lock_guard<std::mutex> gridLock(m_pOGPCL->m_gridMutex);
		std::lock_guard<std::mutex> cellsLock(m_cellsMutex);
		m_cells.m_header = gridHeader();
		m_cells.m_vCell.clear();
		return true;
	}

	bool w_SelectableOctGridPCL::start(void)
	{
		IF_F(!check());
		return m_pT->startThread(getUpdate, this);
	}

	void w_SelectableOctGridPCL::stop(void)
	{
		if (m_pT)
		{
			m_pT->join();
		}
	}

	bool w_SelectableOctGridPCL::check(void)
	{
		return w_ModuleBase::check() && m_pOGPCL && m_pOGPCL->check();
	}

	void w_SelectableOctGridPCL::jsonCmd(const json &request, void *pJSONBase)
	{
		string cmd;
		IF_(!jKv(request, "cmd", cmd));
		json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", false}};
		if (const json *requestId = jK(request, "requestId"))
		{
			reply["requestId"] = *requestId;
		}
		string error;
		if (!m_pOGPCL)
		{
			error = "No linked w_OctreeGridPCL";
		}
		else
		{
			// Serialize Apply, Load and Save against updates and one another.
			std::lock_guard<std::mutex> gridLock(m_pOGPCL->m_gridMutex);
			if (cmd == "getGridConfig" || cmd == "setGridConfig")
			{
				if (cmd == "getGridConfig" || applyGridConfig(request, error))
				{
					reply.update(gridConfigJSON());
				}
			}
			else if (cmd == "getCellSelection" || cmd == "setCellSelection")
			{
				if (cmd == "getCellSelection" || applyCellSelection(request, error))
				{
					reply.update(cellSelectionJSON());
				}
			}
			else if (cmd == "saveConfig")
			{
				if (!saveConfigLocked(true))
				{
					error = "Saving the grid configuration file failed";
				}
			}
			else
			{
				error = "Unsupported selectable grid command";
			}
		}
		reply["bSuccess"] = error.empty();
		if (!error.empty())
		{
			reply["error"] = error;
		}
		if (pJSONBase)
		{
			static_cast<w_JSONBase *>(pJSONBase)->sendJson(reply);
		}
	}

	bool w_SelectableOctGridPCL::saveConfig(bool bExport)
	{
		NULL_F(m_pOGPCL);
		std::lock_guard<std::mutex> gridLock(m_pOGPCL->m_gridMutex);
		return saveConfigLocked(bExport);
	}

	int w_SelectableOctGridPCL::get(SELECTABLE_OCTGRID_CELLS *pOut, uint64_t tExpire,
	                                size_t nMaxCells)
	{
		OPENKAI_RETURN_IF_NULL(pOut, 0);
		std::lock_guard<std::mutex> lock(m_cellsMutex);
		pOut->m_header = m_cells.m_header;
		const size_t count = bExpired(m_cells.m_header.m_tStamp, tExpire)
		                         ? 0
		                         : std::min(nMaxCells, m_cells.m_vCell.size());
		pOut->m_vCell.assign(m_cells.m_vCell.begin(), m_cells.m_vCell.begin() + count);
		return static_cast<int>(count);
	}

	void w_SelectableOctGridPCL::updateDrawAssets(void)
	{
		IF_(!check());
		NULL_(m_pOGPCL->m_pCell);

		// Traverse outside the publication lock so viewers only wait for a swap.
		m_buildCells.clear();
		addCellsRecursive(m_pOGPCL->m_pCell, m_nPminBuild, m_buildCells, m_nMaxCells,
		                  m_bColCellOcc ? &m_vColCellOcc : nullptr);
		std::lock_guard<std::mutex> lock(m_cellsMutex);
		m_cells.m_header = gridHeader();
		m_cells.m_vCell.swap(m_buildCells);
	}

	bool w_SelectableOctGridPCL::saveConfigLocked(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		IF_F(!m_pOGPCL->saveConfigLocked(false));

		json &config = *m_pJ;
		config["w_OctreeGridPCL"] = m_pOGPCL->getName();
		config["nMaxCells"] = m_nMaxCells;
		config["nPminBuild"] = m_nPminBuild;
		if (m_bColCellOcc)
		{
			config["vColCellOcc"] = {m_vColCellOcc.x(), m_vColCellOcc.y(), m_vColCellOcc.z(),
			                         m_vColCellOcc.w()};
		}
		else
		{
			config.erase("vColCellOcc");
		}

		OPENKAI_RETURN_IF(!bExport, true);
		if (m_pOGPCL->m_pJcfg != m_pJcfg && !m_pOGPCL->m_pJcfg->saveToFile())
		{
			return false;
		}
		return m_pJcfg->saveToFile();
	}

	bool w_SelectableOctGridPCL::applyGridConfig(const json &request, string &error)
	{
		Vector3f origin = Vector3f::Zero();
		Vector3f size = Vector3f::Zero();
		uint64_t expireCell = 0;
		uint64_t expirePCL = 0;
		int maxCells = 0;
		int maxLevel = 0;
		int minPoints = 0;
		int windowMedian = 0;
		int windowAverage = 0;
		const bool valid =
		    readSelectionVector(jK(request, "vPorigin"), origin) &&
		    readSelectionVector(jK(request, "vRootCellSize"), size) && size.x() > 0 &&
		    size.y() > 0 &&
		    size.z() > 0 &&
		    readConfigInteger(jK(request, "dTexpireCell"), expireCell) &&
		    readConfigInteger(jK(request, "dTexpirePCL"), expirePCL) &&
		    readConfigInteger(jK(request, "nMaxCells"), maxCells) &&
		    readConfigInteger(jK(request, "nMaxLevel"), maxLevel) &&
		    maxLevel <= kOctGridMaxLevel &&
		    readConfigInteger(jK(request, "nPminBuild"), minPoints) &&
		    readConfigInteger(jK(request, "nWfilMed"), windowMedian) && windowMedian >= 1 &&
		    readConfigInteger(jK(request, "nWfilAvr"), windowAverage) && windowAverage >= 1;
		if (!valid)
		{
			error =
			    "Provide all grid configuration fields as decimal strings: finite origin, positive root size, "
			    "uint64 expiry durations, nonnegative int32 counts, nMaxLevel from 0 to 40, "
			    "and nWfilMed/nWfilAvr from 1 to 2147483647";
			return false;
		}

		const bool geometryChanged = origin != m_pOGPCL->m_vPorigin ||
		                             size != m_pOGPCL->m_vRootCellSize ||
		                             maxLevel != m_pOGPCL->m_nMaxLevel;
		const bool filtersChanged =
		    windowMedian != m_pOGPCL->m_nWfilMed || windowAverage != m_pOGPCL->m_nWfilAvr;
		if (geometryChanged)
		{
			std::lock_guard<std::mutex> lock(m_cellsMutex);
			const SELECTABLE_OCTGRID_HEADER header = {{origin.x(), origin.y(), origin.z()},
			    {size.x(), size.y(), size.z()}, static_cast<uint32_t>(maxLevel), getTns()};
			m_pOGPCL->m_vSelectedCells =
			    remapSelectedCells(gridHeader(), header, m_pOGPCL->m_vSelectedCells);
			if (m_pOGPCL->m_pCell)
			{
				m_pOGPCL->m_pCell->release();
			}
			m_pOGPCL->resetPointInputs();
			m_buildCells.clear();
			m_cells.m_vCell.clear();
			m_pOGPCL->m_vPorigin = origin;
			m_pOGPCL->m_vRootCellSize = size;
			m_pOGPCL->m_nMaxLevel = maxLevel;
			m_cells.m_header = header; // Publish an empty snapshot until the next rebuild.
		}
		m_pOGPCL->m_dTexpireCell = expireCell;
		m_pOGPCL->m_dTexpirePCL = expirePCL;
		m_pOGPCL->m_nWfilMed = windowMedian;
		m_pOGPCL->m_nWfilAvr = windowAverage;
		m_nMaxCells = maxCells;
		m_nPminBuild = minPoints;
		// Re-publish count/limit/expiry changes immediately, even without new input.
		if (!geometryChanged)
		{
			m_pOGPCL->deleteExpiredCells();
			if (filtersChanged)
			{
				m_pOGPCL->updatePointFilters(true);
			}
			updateDrawAssets();
		}
		return true;
	}

	bool w_SelectableOctGridPCL::applyCellSelection(const json &request, string &error)
	{
		Vector3f origin = Vector3f::Zero();
		Vector3f size = Vector3f::Zero();
		const json *level = jK(request, "nMaxLevel");
		const json *ids = jK(request, "cellIDs");
		if (!readSelectionVector(jK(request, "vPorigin"), origin) ||
		    !readSelectionVector(jK(request, "vRootCellSize"), size) ||
		    origin != m_pOGPCL->m_vPorigin ||
		    size != m_pOGPCL->m_vRootCellSize || !level || !level->is_number_integer() ||
		    *level != m_pOGPCL->m_nMaxLevel)
		{
			error = "Selection root and numeric nMaxLevel must match the current grid";
			return false;
		}
		if (!ids || !ids->is_array())
		{
			error = "Provide cellIDs as an array of 32-character hexadecimal IDs";
			return false;
		}

		vector<UUID128> selected;
		selected.reserve(ids->size());
		for (const auto &value : *ids)
		{
			UUID128 id;
			if (!m_pOGPCL->readSelectionID(value, id) ||
			    !octgridValidCellID(id, m_pOGPCL->m_nMaxLevel))
			{
				error = "Invalid selected cell ID for the current grid";
				return false;
			}
			selected.push_back(id);
		}
		m_pOGPCL->m_vSelectedCells.swap(selected);
		return true;
	}

	json w_SelectableOctGridPCL::gridRootJSON(void) const
	{
		json config = json::object();
		config["vPorigin"] = {json(m_pOGPCL->m_vPorigin.x()).dump(),
		                      json(m_pOGPCL->m_vPorigin.y()).dump(),
		                      json(m_pOGPCL->m_vPorigin.z()).dump()};
		config["vRootCellSize"] = {json(m_pOGPCL->m_vRootCellSize.x()).dump(),
		                           json(m_pOGPCL->m_vRootCellSize.y()).dump(),
		                           json(m_pOGPCL->m_vRootCellSize.z()).dump()};
		return config;
	}

	json w_SelectableOctGridPCL::gridConfigJSON(void) const
	{
		json config = gridRootJSON();
		config.update({{"dTexpireCell", std::to_string(m_pOGPCL->m_dTexpireCell)},
		               {"dTexpirePCL", std::to_string(m_pOGPCL->m_dTexpirePCL)},
		               {"nMaxCells", std::to_string(m_nMaxCells)},
		               {"nMaxLevel", std::to_string(m_pOGPCL->m_nMaxLevel)},
		               {"nPminBuild", std::to_string(m_nPminBuild)},
		               {"nWfilMed", std::to_string(m_pOGPCL->m_nWfilMed)},
		               {"nWfilAvr", std::to_string(m_pOGPCL->m_nWfilAvr)}});
		return config;
	}

	json w_SelectableOctGridPCL::cellSelectionJSON(void)
	{
		json config = gridRootJSON();
		config["nMaxLevel"] = m_pOGPCL->m_nMaxLevel;
		config["cellIDs"] = m_pOGPCL->selectedCellIDsJSON();
		config["tStamp"] = std::to_string(getTns());
		return config;
	}

	SELECTABLE_OCTGRID_HEADER w_SelectableOctGridPCL::gridHeader(void) const
	{
		const auto &origin = m_pOGPCL->m_vPorigin;
		const auto &size = m_pOGPCL->m_vRootCellSize;
		return {{origin.x(), origin.y(), origin.z()}, {size.x(), size.y(), size.z()},
		        static_cast<uint32_t>(m_pOGPCL->m_nMaxLevel), getTns()};
	}

	void w_SelectableOctGridPCL::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
			if (!m_pT->bRun())
			{
				break;
			}

			std::lock_guard<std::mutex> gridLock(m_pOGPCL->m_gridMutex);
			updateDrawAssets();
		}
	}
}
