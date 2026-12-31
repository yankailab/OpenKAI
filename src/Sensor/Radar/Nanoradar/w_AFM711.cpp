#include "w_AFM711.h"
#include "../../../UI/w_Console.h"
#ifdef WITH_PROTOCOL
#include "../../../Protocol/w_JSONBase.h"
#endif
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace kai
{
    namespace
    {
        CAN_FRAME message(uint32_t id)
        {
            CAN_FRAME f;
            f.m_id = id;
            f.m_nData = 8;
            return f;
        }

        void require(bool valid, const string &error)
        {
            if (!valid)
            {
                throw std::invalid_argument(error);
            }
        }

        int integer(const json &j, int low, int high, const string &name)
        {
            require(j.is_number_integer(), name + " must be an integer");
            const double v = j.get<double>();
            require(v >= low && v <= high, name + " is outside its supported range");
            return static_cast<int>(v);
        }

        int coordinate(const json &j, double offset, int max, const string &name)
        {
            require(j.is_number(), name + " must be a number");
            const double raw = (j.get<double>() - offset) / 0.2;
            require(std::isfinite(raw) && raw >= -0.00001 && raw <= max + 0.00001 &&
                        std::abs(raw - std::round(raw)) < 0.00001,
                    name + " must be representable in 0.2 m steps");
            return static_cast<int>(std::round(raw));
        }

        bool matches(const json &observed, const json &expected)
        {
            for (auto it = expected.begin(); it != expected.end(); ++it)
            {
                if (!observed.contains(it.key()))
                {
                    return false;
                }
                const auto &v = observed.at(it.key());
                if (v.is_number() && it.value().is_number())
                {
                    if (std::abs(v.get<double>() - it.value().get<double>()) > 0.0001)
                    {
                        return false;
                    }
                }
                else if (v != it.value())
                {
                    return false;
                }
            }
            return true;
        }

        json region(const uint8_t *d)
        {
            return {{"id", d[0] >> 6}, {"maxObjects", d[0] & 63}, {"active", true},
                    {"p1Long", ((d[1] << 5) | (d[2] >> 3)) * .2 - 500},
                    {"p1Lat", (((d[2] & 7) << 8) | d[3]) * .2 - 204.6},
                    {"p2Long", ((d[4] << 5) | (d[5] >> 3)) * .2 - 500},
                    {"p2Lat", (((d[5] & 7) << 8) | d[6]) * .2 - 204.6}};
        }
    }

    w_AFM711::~w_AFM711()
    {
        stop();
    }

    bool w_AFM711::loadConfig()
    {
        stop();
        if (!w_ModuleBase::loadConfig())
        {
            return false;
        }
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        try
        {
            m_sensorId = integer(m_pJ->value("sensorId", json(0)), 0, 7, "sensorId");
            const int timeout =
                integer(m_pJ->value("timeoutMs", json(3000)), 1000, 60000, "timeoutMs");
            const int scanTimeout =
                integer(m_pJ->value("scanTimeoutMs", json(250)), 20, 5000, "scanTimeoutMs");
            m_timeoutNs = static_cast<uint64_t>(timeout) * 1000000;
            m_scanTimeoutNs = static_cast<uint64_t>(scanTimeout) * 1000000;
            m_cursor = m_lastRx = m_lastState = m_parameterStamp = 0;
            m_saveRequests.clear();
            m_saveRequestOrder.clear();
            m_assembling = false;
            m_writes.clear();
            m_seen.clear();
            m_state = json::object();
            m_regions = json::object();
            m_parameters = json::object();
            m_firmware = json::array();
            m_regionStamp.fill(0);
            m_save = {{"status", "idle"}, {"message", "No sensor writes requested"}};
        }
        catch (const std::exception &e)
        {
            LOG_E(e.what());
            return false;
        }
        return true;
    }

    bool w_AFM711::saveConfig(bool bExport)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!w_ModuleBase::saveConfig(false))
        {
            return false;
        }
        (*m_pJ)["sensorId"] = m_sensorId;
        (*m_pJ)["timeoutMs"] = m_timeoutNs / 1000000;
        (*m_pJ)["scanTimeoutMs"] = m_scanTimeoutNs / 1000000;
        return !bExport || m_pJcfg->saveToFile();
    }

    bool w_AFM711::link(InstanceMgr *mgr)
    {
        if (!w_ModuleBase::link(mgr))
        {
            return false;
        }
        auto data = [this, &mgr](const char *key) -> d_DataObjBase *
        {
            string name;
            jKv(*m_pJ, key, name);
            return name.empty() ? nullptr : static_cast<d_DataObjBase *>(mgr->findDataObject(name));
        };
        m_pCANin = dynamic_cast<d_CANFrameStream *>(data("d_CANFrameStreamIn"));
        m_pCANout = dynamic_cast<d_CANFrameStream *>(data("d_CANFrameStreamOut"));
        m_pRadarout = dynamic_cast<d_RadarObjStream *>(data("d_RadarObjStreamOut"));
        if (!m_pCANin || !m_pCANout || m_pCANin == m_pCANout || !m_pRadarout)
        {
            LOG_E("Distinct d_CANFrameStreamIn/Out and d_RadarObjStreamOut are required");
            return false;
        }
        return true;
    }

    bool w_AFM711::check()
    {
        return m_pT && m_pCANin && m_pCANout && m_pRadarout;
    }

    bool w_AFM711::start()
    {
        return check() && m_pT->bStopped() && m_pT->startThread(run, this);
    }

    void w_AFM711::stop()
    {
        if (m_pT)
        {
            m_pT->stop();
            m_pT->join();
        }
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        if (!m_writes.empty())
        {
            m_writes.clear();
            m_save["status"] = "unconfirmed";
            m_save["message"] = "Driver stopped during save; inspect sensor before saving again";
        }
    }

    void w_AFM711::update()
    {
        // A documented read also establishes the peer on a UDP-server CANET.
        {
            std::lock_guard<std::recursive_mutex> lock(m_mutex);
            readParameters();
        }
        while (m_pT->bRun())
        {
            m_pT->autoFPS();
            if (!m_pT->bRun())
            {
                break;
            }
            std::lock_guard<std::recursive_mutex> lock(m_mutex);
            vector<CAN_FRAME> frames;
            m_pCANin->get(frames, m_cursor);
            for (const auto &f : frames)
            {
                m_cursor = std::max(m_cursor, f.m_tStamp);
                receive(f);
            }
            service(getTns());
        }
    }

    void w_AFM711::transmit(CAN_FRAME f)
    {
        f.m_tStamp = m_lastTx = std::max(getTns(), m_lastTx + 1);
        m_pCANout->add({f}, f.m_tStamp);
    }

    void w_AFM711::readParameters()
    {
        if (!m_pCANout || !m_writes.empty())
        {
            return;
        }
        CAN_FRAME f = message(0x500 + m_sensorId * 0x10);
        f.m_pData[0] = 0x16; // Sensitivity read, table 21. Never a write.
        transmit(f);
    }

    void w_AFM711::publish(bool complete, const string &reason)
    {
        if (!m_assembling)
        {
            return;
        }
        m_scan.m_complete = complete;
        m_scan.m_reason = reason;
        m_pRadarout->publish(m_scan);
        ++m_scans;
        if (!complete)
        {
            ++m_incomplete;
        }
        m_assembling = false;
    }

    void w_AFM711::receive(const CAN_FRAME &f)
    {
        uint32_t base = f.m_id - m_sensorId * 0x10;
        // During the last write, the state response may already use the new sensor ID.
        if (!m_writes.empty() && m_writes.front().m_expected.contains("sensorId"))
        {
            const int next = m_writes.front().m_expected.at("sensorId");
            if (f.m_id == static_cast<uint32_t>(0x201 + next * 0x10))
            {
                base = 0x201;
            }
        }
        if (base != 0x201 && base != 0x404 && base != 0x700 && base != 0x60a &&
            base != 0x60b && base != 0x501 && base != 0x502)
        {
            return;
        }
        int length = 8;
        if (base == 0x60a)
        {
            length = 4;
        }
        else if (base == 0x700)
        {
            length = 3;
        }
        if (f.m_bExtended || f.m_bRTR || f.m_nData < length || f.m_nData > 8 || !f.m_tStamp)
        {
            ++m_invalid;
            return;
        }
        ++m_frames;
        m_lastRx = f.m_tStamp;
        const uint8_t *d = f.m_pData;
        if (base == 0x60a)
        {
            publish(false, "next scan arrived before all objects");
            m_scan = {};
            m_seen.clear();
            m_assembling = true;
            m_scan.m_sensorId = m_sensorId;
            m_scan.m_expected = d[0];
            // Figure 10: counter is bytes 1,2 (big endian); version is byte 3 high nibble.
            m_scan.m_measurementCounter = (d[1] << 8) | d[2];
            m_scan.m_interfaceVersion = d[3] >> 4;
            m_scan.m_tStamp = f.m_tStamp;
            if (m_scan.m_interfaceVersion != 0)
            {
                publish(false, "unsupported object interface version");
            }
            else if (!m_scan.m_expected)
            {
                publish(true, "complete");
            }
        }
        else if (base == 0x60b)
        {
            if (!m_assembling)
            {
                ++m_orphans;
                return;
            }
            if (f.m_tStamp - m_scan.m_tStamp > m_scanTimeoutNs)
            {
                publish(false, "scan timeout");
                ++m_orphans;
                return;
            }
            if (!m_seen.insert(d[0]).second)
            {
                ++m_duplicates;
                return;
            }
            RADAR_OBJ o;
            o.m_id = d[0];
            o.m_sensorId = m_sensorId;
            o.m_tStamp = f.m_tStamp;
            o.m_measurementCounter = m_scan.m_measurementCounter;
            o.m_interfaceVersion = m_scan.m_interfaceVersion;
            o.m_longitudinal = ((d[1] << 5) | (d[2] >> 3)) * .1f - 500;
            o.m_lateral = (((d[2] & 7) << 8) | d[3]) * .1f - 102.3f;
            o.m_vLong = ((d[4] << 2) | (d[5] >> 6)) * .25f - 128;
            o.m_vLat = (((d[5] & 63) << 3) | (d[6] >> 5)) * .25f - 64;
            o.m_dynamic = d[6] & 7;
            o.m_rcs = d[7] * .5f - 64;
            m_scan.m_objects.push_back(o);
            if (m_scan.m_objects.size() == m_scan.m_expected)
            {
                publish(true, "complete");
            }
        }
        else if (base == 0x201)
        {
            const int sensor = d[4] & 7;
            if (f.m_id != static_cast<uint32_t>(0x201 + sensor * 0x10))
            {
                ++m_invalid;
                return;
            }
            m_state = {{"sensorId", sensor},
                       {"nvmRead", static_cast<bool>(d[0] & 64)},
                       {"nvmWrite", static_cast<bool>(d[0] & 128)},
                       {"maxDistance", ((d[1] << 2) | (d[2] >> 6)) * 2},
                       {"sortIndex", (d[4] >> 4) & 7},
                       {"radarPower", ((d[3] & 3) << 1) | (d[4] >> 7)},
                       {"outputType", (d[5] >> 2) & 3},
                       {"sendQuality", static_cast<bool>(d[5] & 16)},
                       {"sendExtInfo", static_cast<bool>(d[5] & 32)},
                       {"motionRxState", d[5] >> 6},
                       {"canBaudRate", d[6] >> 5},
                       {"rcsThreshold", (d[7] >> 2) & 7}};
            m_lastState = f.m_tStamp;
        }
        else if (base == 0x700)
        {
            m_firmware = {d[0], d[1], d[2]};
        }
        else if (base == 0x404)
        {
            const int id = d[0] >> 6;
            m_regions[std::to_string(id)] = region(d);
            m_regionStamp[id] = f.m_tStamp;
        }
        else if (base == 0x501)
        {
            // Keep raw replies as evidence; only the documented sensitivity read is decoded.
            m_parameters["lastRead"] = vector<uint8_t>(d, d + 8);
            if ((d[0] & 0x7f) == 0x16 && (d[0] & 0x80) && d[2] <= 10)
            {
                m_parameters["sensitivity"] = d[2];
                m_parameterStamp = f.m_tStamp;
            }
        }
        acknowledge(base, d, f.m_tStamp);
    }

    void w_AFM711::service(uint64_t now)
    {
        if (m_assembling && now - m_scan.m_tStamp >= m_scanTimeoutNs)
        {
            publish(false, "scan timeout");
        }
        if (!m_writes.empty() && now - m_writeStamp > 5 * kNsPerSec)
        {
            if (m_writes.front().m_replyId == 0x404 &&
                !m_writes.front().m_expected.at("active").get<bool>())
            {
                // Disabled regions do not emit 0x404. Continue once, but retain this uncertainty.
                m_save["unverified"] = true;
                finishWrite();
            }
            else
            {
                m_writes.clear();
                m_save["status"] = "unconfirmed";
                m_save["message"] =
                    "No matching acknowledgment/readback. No retry was sent; inspect sensor before saving again.";
                m_save["remaining"] = 0;
            }
        }
    }

    json w_AFM711::config() const
    {
        json result = json::object();
        for (const string key : {"sensorId", "sortIndex", "outputType"})
        {
            if (m_state.contains(key))
            {
                result[key] = m_state.at(key);
            }
        }
        return result;
    }

    json w_AFM711::snapshot(uint64_t now) const
    {
        const RADAR_SCAN scan = m_pRadarout ? m_pRadarout->latest() : RADAR_SCAN{};
        json objects = json::array();
        json regions = json::array();
        for (const auto &o : scan.m_objects)
        {
            objects.push_back({{"id", o.m_id},
                               {"longitudinal", o.m_longitudinal},
                               {"lateral", o.m_lateral},
                               {"vLong", o.m_vLong},
                               {"vLat", o.m_vLat},
                               {"dynamic", o.m_dynamic},
                               {"rcs", o.m_rcs},
                               {"range", o.range()},
                               {"radialVelocity", o.radialVelocity()},
                               {"timestamp", o.m_tStamp}});
        }
        for (auto it = m_regions.begin(); it != m_regions.end(); ++it)
        {
            json r = it.value();
            const auto stamp = m_regionStamp.at(std::stoi(it.key()));
            r["ageMs"] = (now - stamp) / 1000000;
            r["fresh"] = now - stamp < 5 * kNsPerSec;
            regions.push_back(r);
        }
        return {{"connected", m_lastRx && now - m_lastRx < m_timeoutNs},
                {"stateFresh", m_lastState && now - m_lastState < m_timeoutNs},
                {"sensorId", m_sensorId},
                {"state", m_state},
                {"config", config()},
                {"firmware", m_firmware},
                {"regions", regions},
                {"parameters", m_parameters},
                {"parametersFresh", m_parameterStamp && now - m_parameterStamp < m_timeoutNs},
                {"save", m_save},
                {"scan",
                 {{"counter", scan.m_measurementCounter},
                  {"interfaceVersion", scan.m_interfaceVersion},
                  {"expected", scan.m_expected},
                  {"complete", scan.m_complete},
                  {"reason", scan.m_reason},
                  {"timestamp", scan.m_tStamp},
                  {"ageMs", scan.m_tStamp ? json((now - scan.m_tStamp) / 1000000) : json()},
                  {"objects", objects}}},
                {"stats",
                 {{"frames", m_frames},
                  {"scans", m_scans},
                  {"incomplete", m_incomplete},
                  {"invalid", m_invalid},
                  {"duplicates", m_duplicates},
                  {"orphans", m_orphans}}}};
    }

    static int settingLimit(const string &key)
    {
        if (key == "sensorId")
        {
            return 7;
        }
        return key == "sortIndex" ? 2 : 1;
    }

    void w_AFM711::saveSensor(const json &request, uint64_t now)
    {
        require(m_writes.empty(), "A sensor save is already pending");
        require(m_pCANout && m_lastState && now - m_lastState < m_timeoutNs,
                "Fresh radar state is required before saving");
        require(request.contains("requestId") && request["requestId"].is_string(),
                "A unique requestId is required");
        require(request["requestId"].get<string>().size() <= 128, "requestId is too long");
        require(!m_saveRequests.count(request["requestId"].get<string>()),
                "This save request was already submitted");
        const json patch = request.value("config", json::object());
        const json regions = request.value("regions", json::array());
        const json parameters = request.value("parameters", json::object());
        require(patch.is_object() && regions.is_array() && parameters.is_object(),
                "Invalid save payload");
        std::deque<Write> writes;
        // Validate every field before enqueueing any persistent write.
        CAN_FRAME basic = message(0x200 + m_sensorId * 0x10);
        json expected = json::object();
        for (auto it = patch.begin(); it != patch.end(); ++it)
        {
            const string key = it.key();
            require(key == "sensorId" || key == "sortIndex" || key == "outputType",
                    "Unsupported writable setting: " + key);
            const int value = integer(it.value(), 0, settingLimit(key), key);
            if (m_state.contains(key) && m_state[key] == value)
            {
                continue;
            }
            expected[key] = value;
            if (key == "sensorId")
            {
                basic.m_pData[0] |= 2;
                basic.m_pData[4] |= value;
            }
            if (key == "outputType")
            {
                basic.m_pData[0] |= 8;
                basic.m_pData[4] |= value << 3;
            }
            if (key == "sortIndex")
            {
                basic.m_pData[0] |= 64;
                basic.m_pData[5] |= value << 4;
            }
        }
        require(regions.empty() || regions.size() == 3,
                "Submit all three regions together to validate the 64-object total");
        std::set<int> ids;
        int total = 0;
        for (const auto &r : regions)
        {
            require(r.is_object() && r.size() == 7,
                    "Region requires id, active, maxObjects and four coordinates");
            const int id = integer(r.at("id"), 1, 3, "region id");
            require(ids.insert(id).second, "Duplicate region id");
            require(r.at("active").is_boolean(), "Region active must be boolean");
            const bool active = r.at("active");
            const int count = integer(r.at("maxObjects"), 0, 63, "maxObjects");
            const int x1 = coordinate(r.at("p1Long"), -500, 8191, "p1Long");
            const int y1 = coordinate(r.at("p1Lat"), -204.6, 2047, "p1Lat");
            const int x2 = coordinate(r.at("p2Long"), -500, 8191, "p2Long");
            const int y2 = coordinate(r.at("p2Lat"), -204.6, 2047, "p2Lat");
            require(x1 < x2 && y1 > y2, "Region must have p1Long < p2Long and p1Lat > p2Lat");
            if (active)
            {
                total += count;
            }
            // Fresh active-region readback can avoid a redundant flash write.
            const string key = std::to_string(id);
            if (m_regions.contains(key) && now - m_regionStamp[id] < 5 * kNsPerSec &&
                matches(m_regions[key], r))
            {
                continue;
            }
            CAN_FRAME f = message(0x403 + m_sensorId * 0x10);
            auto *d = f.m_pData;
            d[0] = count | (active ? 0xc0 : 0x80);
            d[1] = id;
            d[2] = x1 >> 5;
            d[3] = ((x1 & 31) << 3) | (y1 >> 8);
            d[4] = y1;
            d[5] = x2 >> 5;
            d[6] = ((x2 & 31) << 3) | (y2 >> 8);
            d[7] = y2;
            writes.push_back({f, 0x404, r, -1});
        }
        require(total <= 64, "The three active regions may output at most 64 objects in total");
        // Lower existing limits before increasing others, to avoid transient totals above 64.
        std::stable_sort(
            writes.begin(), writes.end(),
            [this](const Write &a, const Write &b)
            {
                auto priority = [this](const Write &w)
                {
                    if (!w.m_expected.at("active").get<bool>())
                    {
                        return 0;
                    }
                    const string key = std::to_string(w.m_expected.at("id").get<int>());
                    return m_regions.contains(key) &&
                                   w.m_expected.at("maxObjects") < m_regions[key].at("maxObjects")
                               ? 1
                               : 2;
                };
                return priority(a) < priority(b);
            });
        for (auto it = parameters.begin(); it != parameters.end(); ++it)
        {
            require(it.key() == "sensitivity" || it.key() == "regionFilter",
                    "Unsupported parameter: " + it.key());
            const int value = integer(it.value(), 0, it.key() == "sensitivity" ? 10 : 1, it.key());
            // Only reads provide observed values; successful writes never invent readback.
            if (m_parameterStamp && now - m_parameterStamp < m_timeoutNs &&
                m_parameters.contains(it.key()) && m_parameters[it.key()] == value)
            {
                continue;
            }
            CAN_FRAME f = message(0x500 + m_sensorId * 0x10);
            const int command = it.key() == "sensitivity" ? 0x16 : 0x13;
            f.m_pData[0] = command | 0x80;
            f.m_pData[1] = command == 0x16 ? 1 : value;
            if (command == 0x16)
            {
                f.m_pData[2] = value;
            }
            writes.push_back({f, 0x502, {{it.key(), value}}, command});
        }
        // Changing sensor ID is last so all preceding writes address the existing ID.
        if (!expected.empty())
        {
            basic.m_pData[0] |= 0x80;
            basic.m_pData[5] |= 0x80;
            writes.push_back({basic, 0x201, expected, -1});
        }
        m_save = {{"status", writes.empty() ? "unchanged" : "pending"},
                  {"message",
                   writes.empty()
                       ? "No changed settings to write"
                       : "Awaiting sensor acknowledgment; writes are never retried automatically"},
                  {"requestId", request["requestId"]},
                  {"remaining", writes.size()},
                  {"unverified", false}};
        const string requestId = request["requestId"];
        m_saveRequests.insert(requestId);
        m_saveRequestOrder.push_back(requestId);
        if (m_saveRequestOrder.size() > 256)
        {
            m_saveRequests.erase(m_saveRequestOrder.front());
            m_saveRequestOrder.pop_front();
        }
        m_writes = std::move(writes);
        if (!m_writes.empty())
        {
            sendNext(now);
        }
    }

    void w_AFM711::sendNext(uint64_t now)
    {
        if (m_writes.empty())
        {
            return;
        }
        m_writeStamp = std::max(now, getTns());
        transmit(m_writes.front().m_frame);
        m_writeStamp = m_lastTx;
    }

    void w_AFM711::acknowledge(uint32_t id, const uint8_t *d, uint64_t stamp)
    {
        if (m_writes.empty() || stamp <= m_writeStamp)
        {
            return;
        }
        const Write &w = m_writes.front();
        if (id != w.m_replyId)
        {
            return;
        }
        if (id == 0x201)
        {
            if (!matches(m_state, w.m_expected))
            {
                return;
            }
            // Follow the new ID even if the sensor reports an NVM failure.
            if (w.m_expected.contains("sensorId"))
            {
                m_sensorId = w.m_expected["sensorId"];
            }
            if (!m_state.at("nvmWrite").get<bool>())
            {
                m_writes.clear();
                m_save["status"] = "failed";
                m_save["message"] = "Sensor reported NVM write failure";
                return;
            }
        }
        else if (id == 0x404)
        {
            if (!matches(region(d), w.m_expected))
            {
                return;
            }
        }
        else if (id == 0x502)
        {
            if ((d[0] & 0x7f) != w.m_parameter)
            {
                return;
            }
            if (!(d[0] & 0x80))
            {
                m_writes.clear();
                m_save["status"] = "failed";
                m_save["message"] = "Sensor rejected parameter write";
                return;
            }
            // 0x502 acknowledges acceptance; it does not independently prove NVM persistence.
            m_save["parameterAccepted"] = true;
            for (auto it = w.m_expected.begin(); it != w.m_expected.end(); ++it)
            {
                m_parameters.erase(it.key());
            }
            m_parameterStamp = 0;
        }
        finishWrite();
    }

    void w_AFM711::finishWrite()
    {
        m_writes.pop_front();
        m_save["remaining"] = m_writes.size();
        if (m_writes.empty())
        {
            m_save["status"] = m_save.at("unverified").get<bool>() ? "unconfirmed" : "confirmed";
            m_save["message"] =
                m_save.at("unverified").get<bool>()
                    ? "Writes submitted once. Disabled regions provide no readback; verify their settings before saving again."
                    : "Sensor acknowledged settings / matched readback. Power-cycle persistence has not been tested.";
            readParameters();
        }
        else
        {
            sendNext(getTns());
        }
    }

    void w_AFM711::console(void *console)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        w_ModuleBase::console(console);
        if (console)
        {
            static_cast<w_Console *>(console)->addMsg("AFM711 ID=" + std::to_string(m_sensorId) +
            " scans=" + std::to_string(m_scans) + " incomplete=" + std::to_string(m_incomplete));
        }
    }

    void w_AFM711::jsonCmd(const json &request, void *endpoint)
    {
#ifdef WITH_PROTOCOL
        if (!endpoint || !request.is_object() || !request.contains("cmd") ||
            !request["cmd"].is_string())
        {
            return;
        }
        const string cmd = request["cmd"];
        if (cmd != "getRadar" && cmd != "getConfig" && cmd != "readSensor" && cmd != "saveSensor")
        {
            return;
        }
        std::lock_guard<std::recursive_mutex> lock(m_mutex);
        json reply = {{"cmd", cmd}, {"module", getName()}, {"protocol", 1}, {"ok", true}};
        if (request.contains("requestId"))
        {
            reply["requestId"] = request["requestId"];
        }
        try
        {
            require(request.contains("protocol") && request["protocol"] == 1,
                    "Only AFM711 protocol 1 is supported");
            if (cmd == "saveSensor")
            {
                saveSensor(request, getTns());
            }
            if (cmd == "readSensor")
            {
                readParameters();
            }
            reply.update(snapshot(getTns()));
        }
        catch (const std::exception &e)
        {
            reply["ok"] = false;
            reply["error"] = e.what();
        }
        static_cast<w_JSONBase *>(endpoint)->sendJson(reply);
#endif
    }
}
