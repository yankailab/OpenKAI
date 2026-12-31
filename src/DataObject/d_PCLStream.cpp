#include "d_PCLStream.h"

#include <limits>

namespace kai
{
	d_PCLStream::d_PCLStream()
	{
		m_vElement.resize(m_nBuf);
	}

	bool d_PCLStream::loadConfig()
	{
		IF_F(!d_DataObjStream::loadConfig());
		std::unique_lock lock(m_sMutex);
		size_t nBuf = m_nBuf;
		jKv(*m_pJ, "nBuf", nBuf);
		IF_Le_F(nBuf > std::numeric_limits<int>::max(), "Invalid d_PCLStream capacity");
		m_vElement.assign(nBuf, GEOMETRY_POINT());
		m_nBuf = nBuf;
		m_iBset = 0;
		// Initial allocation is not a publication. Reloading an existing
		// stream does notify readers that its retained history was cleared.
		if (getTstamp())
		{
			updateTstamp();
		}
		return true;
	}

	bool d_PCLStream::saveConfig(bool bExport)
	{
		IF_F(!d_DataObjStream::saveConfig(false));
		{
			std::shared_lock lock(m_sMutex);
			(*m_pJ)["nBuf"] = m_nBuf;
		}
		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool d_PCLStream::clear(size_t nBuf)
	{
		std::unique_lock lock(m_sMutex);
		IF_F(nBuf > std::numeric_limits<int>::max());
		if (nBuf)
		{
			m_nBuf = nBuf;
		}
		m_vElement.assign(m_nBuf, GEOMETRY_POINT());
		m_iBset = 0;
		updateTstamp();
		return true;
	}

	uint64_t d_PCLStream::get(vector<GEOMETRY_POINT> &dest, uint64_t tStampFrom)
	{
		return d_DataObjStream::get(dest, tStampFrom);
	}
}
