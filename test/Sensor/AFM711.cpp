#ifdef OPENKAI_AFM711_TEST
#include "../../src/Sensor/Radar/Nanoradar/w_AFM711.h"
#include "../../src/Protocol/w_JSONBase.h"

#include <cassert>
#include <iostream>
#include <thread>

namespace kai
{
    struct AFM711TestAccess
    {
        static void attach(w_AFM711 &d, d_CANFrameStream &rx, d_CANFrameStream &tx,
                           d_RadarObjStream &out)
        {
            d.m_pCANin = &rx;
            d.m_pCANout = &tx;
            d.m_pRadarout = &out;
        }

        static void receive(w_AFM711 &d, const CAN_FRAME &f)
        {
            d.receive(f);
        }

        static void tick(w_AFM711 &d, uint64_t t)
        {
            d.service(t);
        }

        static json snapshot(w_AFM711 &d)
        {
            return d.snapshot(getTns());
        }

        static void save(w_AFM711 &d, const json &j)
        {
            d.saveSensor(j, getTns());
        }

        static void read(w_AFM711 &d)
        {
            d.readParameters();
        }

        static uint64_t sent(w_AFM711 &d)
        {
            return d.m_writeStamp;
        }
    };
}

using A = kai::AFM711TestAccess;

namespace
{
    using namespace kai;

    CAN_FRAME frame(uint32_t id, std::initializer_list<uint8_t> bytes, uint64_t stamp = 0)
    {
        CAN_FRAME f;
        f.m_id = id;
        f.m_nData = bytes.size();
        std::copy(bytes.begin(), bytes.end(), f.m_pData);
        f.m_tStamp = stamp ? stamp : getTns();
        return f;
    }

    struct Harness
    {
        d_CANFrameStream m_rx;
        d_CANFrameStream m_tx;
        d_RadarObjStream m_objects;
        JsonCfg m_cfg;
        w_AFM711 m_driver;

        Harness()
        {
            m_cfg.setJson({{"class", "w_AFM711"}, {"thread", {{"fps", 200}}}});
            m_driver.setName("radar");
            m_driver.setConfig(&m_cfg, m_cfg.getJson());
            assert(m_driver.loadConfig());
            A::attach(m_driver, m_rx, m_tx, m_objects);
        }

        void state(uint8_t id = 0, uint8_t sort = 1, uint64_t stamp = 0)
        {
            A::receive(m_driver,
                       frame(0x201 + id * 0x10,
                             {0xc0, 0x14, 0, 0, static_cast<uint8_t>(id | (sort << 4)), 4, 0, 0},
                             stamp));
        }

        vector<CAN_FRAME> sent()
        {
            vector<CAN_FRAME> v;
            m_tx.get(v);
            return v;
        }
    };

    bool near(float a, float b)
    {
        return std::abs(a - b) < .0001;
    }

    json request(const string &id, const json &config = json::object())
    {
        return {{"requestId", id}, {"config", config}};
    }

    void decoding()
    {
        Harness h;
        A::receive(h.m_driver, frame(0x60a, {1, 0x12, 0x34, 0}));
        // Protocol section 9.4: table's final byte is 0x80 (prose has a typo).
        A::receive(h.m_driver, frame(0x60b, {0x57, 0x9d, 0x34, 0x1d, 0x47, 0xa0, 0x02, 0x80}));
        auto s = h.m_objects.latest();
        assert(s.m_complete && s.m_measurementCounter == 0x1234 && s.m_objects.size() == 1);
        auto o = s.m_objects[0];
        assert(o.m_id == 87 && near(o.m_longitudinal, 3) && near(o.m_lateral, 3));
        assert(near(o.m_vLong, -56.5) && near(o.m_vLat, 0) && near(o.m_rcs, 0) && o.m_dynamic == 2);
        assert(near(o.range(), std::sqrt(18.f)) &&
               near(o.radialVelocity(), -56.5f / std::sqrt(2.f)));
        A::receive(h.m_driver, frame(0x60a, {2, 0xff, 0xff, 0}));
        A::receive(h.m_driver, frame(0x60b, {0, 0, 0, 0, 0, 0, 0, 0}));
        A::receive(h.m_driver, frame(0x60b, {255, 255, 255, 255, 255, 255, 255, 255}));
        s = h.m_objects.latest();
        assert(s.m_complete && s.m_measurementCounter == 65535);
        assert(near(s.m_objects[0].m_longitudinal, -500) && near(s.m_objects[0].m_lateral, -102.3));
        assert(near(s.m_objects[1].m_longitudinal, 319.1) && near(s.m_objects[1].m_lateral, 102.4));
        assert(near(s.m_objects[1].m_vLong, 127.75) && near(s.m_objects[1].m_vLat, 63.75) &&
               near(s.m_objects[1].m_rcs, 63.5));
        A::receive(h.m_driver, frame(0x60a, {0, 0, 0, 0}));
        s = h.m_objects.latest();
        assert(s.m_complete && s.m_objects.empty() && s.m_measurementCounter == 0);
        vector<RADAR_OBJ> history;
        h.m_objects.get(history);
        assert(history.size() == 3);
        const auto stamp = s.m_tStamp;
        // Other sensor must not contaminate scan.
        A::receive(h.m_driver, frame(0x61a, {1, 0, 1, 0}));
        assert(h.m_objects.latest().m_tStamp == stamp);
    }

    void brokenScans()
    {
        Harness h;
        auto header = frame(0x60a, {2, 0, 1, 0});
        A::receive(h.m_driver, header);
        auto obj = frame(0x60b, {1, 0, 0, 0, 0, 0, 0, 0});
        A::receive(h.m_driver, obj);
        A::receive(h.m_driver, obj);
        A::receive(h.m_driver, frame(0x60a, {0, 0, 2, 0}));
        auto status = A::snapshot(h.m_driver);
        assert(status["stats"]["incomplete"] == 1 && status["stats"]["duplicates"] == 1);
        assert(h.m_objects.latest().m_objects.empty());
        header = frame(0x60a, {1, 0, 3, 0});
        A::receive(h.m_driver, header);
        A::tick(h.m_driver, header.m_tStamp + 300000000);
        assert(!h.m_objects.latest().m_complete);
        A::receive(h.m_driver, obj);
        assert(A::snapshot(h.m_driver)["stats"]["orphans"] == 1);
        A::receive(h.m_driver, frame(0x60a, {1, 0, 4, 0x10}));
        A::receive(h.m_driver, obj);
        assert(!h.m_objects.latest().m_complete && h.m_objects.latest().m_interfaceVersion == 1);
        auto bad = frame(0x60a, {0, 0, 5});
        A::receive(h.m_driver, bad);
        bad = frame(0x60a, {0, 0, 5, 0});
        bad.m_bRTR = true;
        A::receive(h.m_driver, bad);
        bad.m_bRTR = false;
        bad.m_bExtended = true;
        A::receive(h.m_driver, bad);
        assert(A::snapshot(h.m_driver)["stats"]["invalid"] == 3);
    }

    void basicSaves()
    {
        Harness h;
        h.state();
        assert(h.m_driver.saveConfig(false));
        assert(h.sent().empty());
        A::read(h.m_driver);
        assert(h.sent().size() == 1 && h.sent()[0].m_pData[0] == 0x16);
        h.m_tx.clear(0);
        A::save(h.m_driver, request("unchanged", {{"sensorId", 0}}));
        assert(h.sent().empty());
        for (const auto &j :
             {request("bad", {{"sortIndex", 3}}), request("bad", {{"sensorId", -1}}),
              request("bad", {{"outputType", 2}}), request("bad", {{"canBaudRate", 2}}),
              request("bad", {{"sensorId", 1.5}})})
        {
            bool rejected = false;
            try
            {
                A::save(h.m_driver, j);
            }
            catch (...)
            {
                rejected = true;
            }
            assert(rejected && h.sent().empty());
        }
        A::save(h.m_driver, request("id", {{"sensorId", 1}}));
        auto sent = h.sent();
        assert(sent.size() == 1 && sent[0].m_id == 0x200);
        const uint8_t expected[] = {0x82, 0, 0, 0, 1, 0x80, 0, 0};
        assert(!memcmp(sent[0].m_pData, expected, 8));
        h.state(1, 1, sent[0].m_tStamp - 1);
        assert(A::snapshot(h.m_driver)["save"]["status"] == "pending");
        h.state(1, 1, sent[0].m_tStamp + 1);
        auto status = A::snapshot(h.m_driver);
        assert(status["save"]["status"] == "confirmed" && status["sensorId"] == 1);
        assert(h.sent().size() == 2 && h.sent().back().m_id == 0x510 &&
               h.sent().back().m_pData[0] == 0x16);
        bool rejected = false;
        try
        {
            A::save(h.m_driver, request("id", {{"sensorId", 2}}));
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected);
    }

    void timeoutNoRetry()
    {
        Harness h;
        h.state();
        A::save(h.m_driver, request("timeout", {{"sortIndex", 2}}));
        const auto stamp = A::sent(h.m_driver);
        A::tick(h.m_driver, stamp + 6 * kNsPerSec);
        A::tick(h.m_driver, stamp + 30 * kNsPerSec);
        assert(h.sent().size() == 1);
        const auto status = A::snapshot(h.m_driver)["save"];
        assert(status["status"] == "unconfirmed" && status["requestId"] == "timeout");
    }

    void regions()
    {
        Harness h;
        h.state();
        json regions = json::array();
        for (int i = 1; i <= 3; ++i)
        {
            regions.push_back({{"id", i},
                               {"active", i == 1},
                               {"maxObjects", i == 1 ? 63 : 0},
                               {"p1Long", 0},
                               {"p1Lat", 3},
                               {"p2Long", 20},
                               {"p2Lat", -3}});
        }
        auto r = request("regions");
        r["regions"] = regions;
        auto bad = r;
        bad["regions"][1]["active"] = true;
        bad["regions"][1]["maxObjects"] = 2;
        bool rejected = false;
        try
        {
            A::save(h.m_driver, bad);
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected && h.sent().empty());
        A::save(h.m_driver, r);
        assert(h.sent().size() == 1 && h.sent()[0].m_pData[1] == 2);
        A::tick(h.m_driver, A::sent(h.m_driver) + 6 * kNsPerSec);
        assert(h.sent().size() == 2 && h.sent()[1].m_pData[1] == 3);
        A::tick(h.m_driver, A::sent(h.m_driver) + 6 * kNsPerSec);
        const auto sent = h.sent();
        assert(sent.size() == 3);
        const uint8_t expected[] = {0xff, 1, 0x4e, 0x24, 0x0e, 0x51, 0x43, 0xf0};
        assert(!memcmp(sent[2].m_pData, expected, 8));
        A::receive(h.m_driver, frame(0x404, {0x7f, 0x4e, 0x24, 0x0e, 0x51, 0x43, 0xf0, 0},
                                     sent[2].m_tStamp + 1));
        assert(A::snapshot(h.m_driver)["save"]["status"] == "unconfirmed");
        // No extra region write follows the two unacknowledgeable disables.
        const auto frames = h.sent();
        assert(std::count_if(frames.begin(), frames.end(),
                             [](const auto &f)
                             {
                                 return f.m_id == 0x403;
                             }) == 3);
    }

    struct w_Reply : w_JSONBase
    {
        json m_last;

        bool sendJson(const json &j) override
        {
            m_last = j;
            return true;
        }
    };

    void commandsAndLifecycle()
    {
        Harness h;
        h.state();
        w_Reply reply;
        for (const string cmd : {"getRadar", "getConfig"})
        {
            h.m_driver.jsonCmd({{"cmd", cmd}, {"protocol", 1}}, &reply);
            assert(reply.m_last["ok"] == true && h.sent().empty());
        }
        h.m_driver.jsonCmd({{"cmd", "saveSensor"},
                            {"protocol", 0},
                            {"requestId", "old"},
                            {"config", {{"sensorId", 1}}}},
                           &reply);
        assert(reply.m_last["ok"] == false && h.sent().empty());
        h.m_driver.jsonCmd({{"cmd", "saveSensor"},
                            {"protocol", 1},
                            {"requestId", "sensitivity"},
                            {"parameters", {{"sensitivity", 6}}}},
                           &reply);
        assert(
            reply.m_last["ok"] == true && h.sent().size() == 1 && h.sent()[0].m_pData[0] == 0x96);
        A::receive(h.m_driver, frame(0x502, {0x93, 0, 0, 0, 0, 0, 0, 0}, h.sent()[0].m_tStamp + 1));
        assert(A::snapshot(h.m_driver)["save"]["status"] == "pending");
        A::receive(h.m_driver, frame(0x502, {0x16, 0, 0, 0, 0, 0, 0, 0}, h.sent()[0].m_tStamp + 2));
        assert(A::snapshot(h.m_driver)["save"]["status"] == "failed");
        Harness worker;
        assert(worker.m_driver.start());
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        worker.m_driver.stop();
        assert(worker.m_driver.bStopped());
        auto writes = worker.sent();
        assert(writes.size() == 1 && writes[0].m_pData[0] == 0x16);
    }
}

int main()
{
    decoding();
    brokenScans();
    basicSaves();
    timeoutNoRetry();
    regions();
    commandsAndLifecycle();
    std::cout << "AFM711 protocol, stream, save gating, and lifecycle tests passed\n";
}
#endif
