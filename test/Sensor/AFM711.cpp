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
        static void attach(w_AFM711 &device, d_CANFrameStream &rx, d_CANFrameStream &tx,
                           d_RadarObjStream &out)
        {
            device.m_pCANin = &rx;
            device.m_pCANout = &tx;
            device.m_pRadarout = &out;
        }

        static void receive(w_AFM711 &device, const CAN_FRAME &frame)
        {
            device.receive(frame);
        }

        static void tick(w_AFM711 &device, uint64_t nowNs)
        {
            device.service(nowNs);
        }

        static json snapshot(w_AFM711 &device)
        {
            return device.snapshot(getTns());
        }

        static void save(w_AFM711 &device, const json &config)
        {
            device.saveSensor(config, getTns());
        }

        static void read(w_AFM711 &device)
        {
            device.readParameters();
        }

        static uint64_t sent(w_AFM711 &device)
        {
            return device.m_writeStamp;
        }
    };
}

using A = kai::AFM711TestAccess;

namespace
{
    using namespace kai;

    CAN_FRAME frame(uint32_t id, std::initializer_list<uint8_t> bytes, uint64_t stamp = 0)
    {
        CAN_FRAME frame;
        frame.m_id = id;
        frame.m_nData = bytes.size();
        std::copy(bytes.begin(), bytes.end(), frame.m_pData);
        frame.m_tStamp = stamp ? stamp : getTns();
        return frame;
    }

    struct Harness
    {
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
            vector<CAN_FRAME> frames;
            m_tx.get(frames);
            return frames;
        }

        d_CANFrameStream m_rx;
        d_CANFrameStream m_tx;
        d_RadarObjStream m_objects;
        JsonCfg m_cfg;
        w_AFM711 m_driver;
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
        Harness harness;
        A::receive(harness.m_driver, frame(0x60a, {1, 0x12, 0x34, 0}));
        // Protocol section 9.4: table's final byte is 0x80 (prose has a typo).
        A::receive(harness.m_driver,
                   frame(0x60b, {0x57, 0x9d, 0x34, 0x1d, 0x47, 0xa0, 0x02, 0x80}));
        auto snapshot = harness.m_objects.latest();
        assert(snapshot.m_complete && snapshot.m_measurementCounter == 0x1234 &&
               snapshot.m_objects.size() == 1);
        auto object = snapshot.m_objects[0];
        assert(object.m_id == 87 && near(object.m_longitudinal, 3) && near(object.m_lateral, 3));
        assert(near(object.m_vLong, -56.5) && near(object.m_vLat, 0) && near(object.m_rcs, 0) &&
               object.m_dynamic == 2);
        assert(near(object.range(), std::sqrt(18.f)) &&
               near(object.radialVelocity(), -56.5f / std::sqrt(2.f)));
        A::receive(harness.m_driver, frame(0x60a, {2, 0xff, 0xff, 0}));
        A::receive(harness.m_driver, frame(0x60b, {0, 0, 0, 0, 0, 0, 0, 0}));
        A::receive(harness.m_driver, frame(0x60b, {255, 255, 255, 255, 255, 255, 255, 255}));
        snapshot = harness.m_objects.latest();
        assert(snapshot.m_complete && snapshot.m_measurementCounter == 65535);
        assert(near(snapshot.m_objects[0].m_longitudinal, -500) &&
               near(snapshot.m_objects[0].m_lateral, -102.3));
        assert(near(snapshot.m_objects[1].m_longitudinal, 319.1) &&
               near(snapshot.m_objects[1].m_lateral, 102.4));
        assert(near(snapshot.m_objects[1].m_vLong, 127.75) &&
               near(snapshot.m_objects[1].m_vLat, 63.75) &&
               near(snapshot.m_objects[1].m_rcs, 63.5));
        A::receive(harness.m_driver, frame(0x60a, {0, 0, 0, 0}));
        snapshot = harness.m_objects.latest();
        assert(snapshot.m_complete && snapshot.m_objects.empty() &&
               snapshot.m_measurementCounter == 0);
        vector<RADAR_OBJ> history;
        harness.m_objects.get(history);
        assert(history.size() == 3);
        const auto stamp = snapshot.m_tStamp;
        // Other sensor must not contaminate scan.
        A::receive(harness.m_driver, frame(0x61a, {1, 0, 1, 0}));
        assert(harness.m_objects.latest().m_tStamp == stamp);
    }

    void brokenScans()
    {
        Harness harness;
        auto header = frame(0x60a, {2, 0, 1, 0});
        A::receive(harness.m_driver, header);
        auto obj = frame(0x60b, {1, 0, 0, 0, 0, 0, 0, 0});
        A::receive(harness.m_driver, obj);
        A::receive(harness.m_driver, obj);
        A::receive(harness.m_driver, frame(0x60a, {0, 0, 2, 0}));
        auto status = A::snapshot(harness.m_driver);
        assert(status["stats"]["incomplete"] == 1 && status["stats"]["duplicates"] == 1);
        assert(harness.m_objects.latest().m_objects.empty());
        header = frame(0x60a, {1, 0, 3, 0});
        A::receive(harness.m_driver, header);
        A::tick(harness.m_driver, header.m_tStamp + 300000000);
        assert(!harness.m_objects.latest().m_complete);
        A::receive(harness.m_driver, obj);
        assert(A::snapshot(harness.m_driver)["stats"]["orphans"] == 1);
        A::receive(harness.m_driver, frame(0x60a, {1, 0, 4, 0x10}));
        A::receive(harness.m_driver, obj);
        assert(!harness.m_objects.latest().m_complete &&
               harness.m_objects.latest().m_interfaceVersion == 1);
        auto bad = frame(0x60a, {0, 0, 5});
        A::receive(harness.m_driver, bad);
        bad = frame(0x60a, {0, 0, 5, 0});
        bad.m_bRTR = true;
        A::receive(harness.m_driver, bad);
        bad.m_bRTR = false;
        bad.m_bExtended = true;
        A::receive(harness.m_driver, bad);
        assert(A::snapshot(harness.m_driver)["stats"]["invalid"] == 3);
    }

    void basicSaves()
    {
        Harness harness;
        harness.state();
        assert(harness.m_driver.saveConfig(false));
        assert(harness.sent().empty());
        A::read(harness.m_driver);
        assert(harness.sent().size() == 1 && harness.sent()[0].m_pData[0] == 0x16);
        harness.m_tx.clear(0);
        A::save(harness.m_driver, request("unchanged", {{"sensorId", 0}}));
        assert(harness.sent().empty());
        for (const auto &requestBody :
             {request("bad", {{"sortIndex", 3}}), request("bad", {{"sensorId", -1}}),
              request("bad", {{"outputType", 2}}), request("bad", {{"canBaudRate", 2}}),
              request("bad", {{"sensorId", 1.5}})})
        {
            bool rejected = false;
            try
            {
                A::save(harness.m_driver, requestBody);
            }
            catch (...)
            {
                rejected = true;
            }
            assert(rejected && harness.sent().empty());
        }
        A::save(harness.m_driver, request("id", {{"sensorId", 1}}));
        auto sent = harness.sent();
        assert(sent.size() == 1 && sent[0].m_id == 0x200);
        constexpr uint8_t kExpected[] = {0x82, 0, 0, 0, 1, 0x80, 0, 0};
        assert(!memcmp(sent[0].m_pData, kExpected, 8));
        harness.state(1, 1, sent[0].m_tStamp - 1);
        assert(A::snapshot(harness.m_driver)["save"]["status"] == "pending");
        harness.state(1, 1, sent[0].m_tStamp + 1);
        auto status = A::snapshot(harness.m_driver);
        assert(status["save"]["status"] == "confirmed" && status["sensorId"] == 1);
        assert(harness.sent().size() == 2 && harness.sent().back().m_id == 0x510 &&
               harness.sent().back().m_pData[0] == 0x16);
        bool rejected = false;
        try
        {
            A::save(harness.m_driver, request("id", {{"sensorId", 2}}));
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected);
    }

    void timeoutNoRetry()
    {
        Harness harness;
        harness.state();
        A::save(harness.m_driver, request("timeout", {{"sortIndex", 2}}));
        const auto stamp = A::sent(harness.m_driver);
        A::tick(harness.m_driver, stamp + 6 * kNsPerSec);
        A::tick(harness.m_driver, stamp + 30 * kNsPerSec);
        assert(harness.sent().size() == 1);
        const auto status = A::snapshot(harness.m_driver)["save"];
        assert(status["status"] == "unconfirmed" && status["requestId"] == "timeout");
    }

    void regions()
    {
        Harness harness;
        harness.state();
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
        auto regionRequest = request("regions");
        regionRequest["regions"] = regions;
        auto bad = regionRequest;
        bad["regions"][1]["active"] = true;
        bad["regions"][1]["maxObjects"] = 2;
        bool rejected = false;
        try
        {
            A::save(harness.m_driver, bad);
        }
        catch (...)
        {
            rejected = true;
        }
        assert(rejected && harness.sent().empty());
        A::save(harness.m_driver, regionRequest);
        assert(harness.sent().size() == 1 && harness.sent()[0].m_pData[1] == 2);
        A::tick(harness.m_driver, A::sent(harness.m_driver) + 6 * kNsPerSec);
        assert(harness.sent().size() == 2 && harness.sent()[1].m_pData[1] == 3);
        A::tick(harness.m_driver, A::sent(harness.m_driver) + 6 * kNsPerSec);
        const auto sent = harness.sent();
        assert(sent.size() == 3);
        constexpr uint8_t kExpected[] = {0xff, 1, 0x4e, 0x24, 0x0e, 0x51, 0x43, 0xf0};
        assert(!memcmp(sent[2].m_pData, kExpected, 8));
        A::receive(harness.m_driver, frame(0x404, {0x7f, 0x4e, 0x24, 0x0e, 0x51, 0x43, 0xf0, 0},
                                           sent[2].m_tStamp + 1));
        assert(A::snapshot(harness.m_driver)["save"]["status"] == "unconfirmed");
        // No extra region write follows the two unacknowledgeable disables.
        const auto frames = harness.sent();
        assert(std::count_if(frames.begin(), frames.end(),
                             [](const auto &frame)
                             {
                                 return frame.m_id == 0x403;
                             }) == 3);
    }

    struct w_Reply : w_JSONBase
    {
        bool sendJson(const json &message) override
        {
            m_last = message;
            return true;
        }

        json m_last;
    };

    void commandsAndLifecycle()
    {
        Harness harness;
        harness.state();
        w_Reply reply;
        for (const string cmd : {"getRadar", "getConfig"})
        {
            harness.m_driver.jsonCmd({{"cmd", cmd}, {"protocol", 1}}, &reply);
            assert(reply.m_last["ok"] == true && harness.sent().empty());
        }
        harness.m_driver.jsonCmd({{"cmd", "saveSensor"},
                                  {"protocol", 0},
                                  {"requestId", "old"},
                                  {"config", {{"sensorId", 1}}}},
                                 &reply);
        assert(reply.m_last["ok"] == false && harness.sent().empty());
        harness.m_driver.jsonCmd({{"cmd", "saveSensor"},
                                  {"protocol", 1},
                                  {"requestId", "sensitivity"},
                                  {"parameters", {{"sensitivity", 6}}}},
                                 &reply);
        assert(
            reply.m_last["ok"] == true && harness.sent().size() == 1 &&
               harness.sent()[0].m_pData[0] == 0x96);
        A::receive(harness.m_driver,
                   frame(0x502, {0x93, 0, 0, 0, 0, 0, 0, 0}, harness.sent()[0].m_tStamp + 1));
        assert(A::snapshot(harness.m_driver)["save"]["status"] == "pending");
        A::receive(harness.m_driver,
                   frame(0x502, {0x16, 0, 0, 0, 0, 0, 0, 0}, harness.sent()[0].m_tStamp + 2));
        assert(A::snapshot(harness.m_driver)["save"]["status"] == "failed");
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
