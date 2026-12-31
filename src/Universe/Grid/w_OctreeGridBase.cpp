#include "w_OctreeGridBase.h"

namespace kai
{
	// Lowest bit of the path prefix at this depth, above the padding and depth field.
	static constexpr unsigned pathOffset(unsigned depth)
	{
		return kOctGridDepthBits + 3 * (kOctGridMaxLevel - depth);
	}

	bool octgridValidCellID(const UUID128 &id, int maxLevel)
	{
		const unsigned depth = octgridCellDepth(id);
		IF_F(maxLevel < 0 || maxLevel > kOctGridMaxLevel ||
		     depth > static_cast<unsigned>(maxLevel) ||
		     id.m_uint64[1] >> 62);

		// Below the path prefix only the six depth bits may be set.
		const unsigned offset = pathOffset(depth);
		const uint64_t mask = (static_cast<uint64_t>(1) << (offset % 64)) - 1;
		if (offset >= 64)
		{
			return id.m_uint64[0] == depth && (id.m_uint64[1] & mask) == 0;
		}
		return (id.m_uint64[0] & mask) == depth;
	}

	unsigned octgridCellChild(const UUID128 &id, unsigned level)
	{
		OPENKAI_RETURN_IF(level >= kOctGridMaxLevel, 0);
		const unsigned bit = pathOffset(level + 1);
		const unsigned word = bit / 64;
		const unsigned shift = bit % 64;
		return ((id.m_uint64[word] >> shift) |
		        (word == 0 && shift > 61 ? id.m_uint64[1] << (64 - shift) : 0)) & 7;
	}

	bool octgridChildID(const UUID128 &parent, uint8_t child, UUID128 &id)
	{
		IF_F(child >= kOctants || !octgridValidCellID(parent, kOctGridMaxLevel - 1));
		id = parent;
		++id.m_uint64[0]; // The validated depth cannot carry into the path.
		id |= UUID128(child) << pathOffset(octgridCellDepth(id));
		return true;
	}

	bool octgridCellBox(const std::array<float, 3> &origin, const std::array<float, 3> &rootSize,
	                    int maxLevel, const UUID128 &id, std::array<float, 3> &center,
	                    std::array<float, 3> &size)
	{
		IF_F(!octgridValidCellID(id, maxLevel));
		const unsigned depth = octgridCellDepth(id);
		std::array<double, 3> cellCenter = {origin[0], origin[1], origin[2]};
		std::array<double, 3> cellSize = {rootSize[0], rootSize[1], rootSize[2]};
		for (unsigned level = 0; level < depth; ++level)
		{
			const unsigned child = octgridCellChild(id, level);
			for (unsigned axis = 0; axis < 3; ++axis)
			{
				cellCenter[axis] += cellSize[axis] * ((child & (4 >> axis)) ? 0.25 : -0.25);
				cellSize[axis] *= 0.5;
			}
		}
		for (unsigned axis = 0; axis < 3; ++axis)
		{
			center[axis] = static_cast<float>(cellCenter[axis]);
			size[axis] = static_cast<float>(cellSize[axis]);
		}
		return true;
	}

	w_OctreeGridBase::w_OctreeGridBase()
	{
	}

	w_OctreeGridBase::~w_OctreeGridBase()
	{
	}

	bool w_OctreeGridBase::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;
		jKv<float>(config, "vPorigin", m_vPorigin);
		jKv<float>(config, "vRootCellSize", m_vRootCellSize);
		jKv(config, "nMaxLevel", m_nMaxLevel);

		IF_Le_F(m_nMaxLevel < 0 || m_nMaxLevel > kOctGridMaxLevel,
		        "Invalid nMaxLevel: " + i2str(m_nMaxLevel));
		IF_Le_F(!m_vPorigin.allFinite(), "Invalid vPorigin");
		IF_Le_F(!m_vRootCellSize.allFinite() || m_vRootCellSize.x() <= 0.0f ||
		            m_vRootCellSize.y() <= 0.0f || m_vRootCellSize.z() <= 0.0f,
		        "Invalid vRootCellSize");

		return true;
	}

	bool w_OctreeGridBase::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));
		json &config = *m_pJ;
		config["vPorigin"] = {m_vPorigin.x(), m_vPorigin.y(), m_vPorigin.z()};
		config["vRootCellSize"] = {m_vRootCellSize.x(), m_vRootCellSize.y(), m_vRootCellSize.z()};
		config["nMaxLevel"] = m_nMaxLevel;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_OctreeGridBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		return true;
	}

	bool w_OctreeGridBase::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_OctreeGridBase::check(void)
	{
		return this->w_ModuleBase::check();
	}

	void w_OctreeGridBase::updateOctree(void)
	{
		IF_(!check());
	}

	void w_OctreeGridBase::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateOctree();
		}
	}

}
