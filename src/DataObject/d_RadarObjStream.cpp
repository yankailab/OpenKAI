#include "d_RadarObjStream.h"

namespace kai
{
    d_RadarObjStream::d_RadarObjStream()
    {
        clear();
    }

    bool d_RadarObjStream::loadConfig()
    {
        if (!d_DataObjStream::loadConfig())
        {
            return false;
        }
        jKv(*m_pJ, "nBuf", m_nBuf);
        return clear(m_nBuf);
    }

    bool d_RadarObjStream::saveConfig(bool bExport)
    {
        if (!d_DataObjStream::saveConfig(false))
        {
            return false;
        }
        {
            std::shared_lock lock(m_sMutex);
            (*m_pJ)["nBuf"] = m_nBuf;
        }
        return !bExport || m_pJcfg->saveToFile();
    }

    bool d_RadarObjStream::clear(size_t nBuf)
    {
        std::unique_lock lock(m_sMutex);
        if (nBuf > 1000000)
        {
            return false;
        }
        if (nBuf)
        {
            m_nBuf = nBuf;
        }
        if (!m_nBuf || m_nBuf > 1000000)
        {
            return false;
        }
        m_vElement.assign(m_nBuf, RADAR_OBJ{});
        m_iBset = 0;
        m_latest = {};
        updateTstamp();
        return true;
    }

    void d_RadarObjStream::publish(const RADAR_SCAN &scan)
    {
        std::unique_lock lock(m_sMutex);
        for (const auto &object : scan.m_objects)
        {
            m_vElement[m_iBset] = object;
            m_iBset = (m_iBset + 1) % m_vElement.size();
        }
        m_latest = scan;
        updateTstamp(scan.m_tStamp);
    }

    RADAR_SCAN d_RadarObjStream::latest()
    {
        // d_DataObjStream's mutex is shared by snapshot and history operations.
        std::shared_lock lock(m_sMutex);
        return m_latest;
    }
}
