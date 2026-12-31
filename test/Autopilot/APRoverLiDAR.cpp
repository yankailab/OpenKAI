#include "../../samples/APRoverLiDAR/w_APRoverLiDAR.h"
#include "../../src/Universe/Grid/w_SelectableOctGridPCL.h"

#include <cassert>
#include <cmath>
#include <iostream>
#if defined(USE_SCEPTER_SDK) && defined(USE_WSSERVER) && defined(WITH_NET)
#include "../../src/Vision/RGBD/w_Scepter.h"
#endif

namespace
{

    using namespace kai;

    class w_GridHarness : public w_OctreeGridPCL
    {
    public:
        void add(unsigned count, uint64_t stamp = getTns())
        {
            std::lock_guard<std::mutex> lock(m_gridMutex);
            GEOMETRY_POINT point;
            point.m_vP = {0, 0, 0};
            for (unsigned i = 0; i < count; ++i)
            {
                addCellPoint(point, stamp);
            }
            updatePointFilters();
        }

        void tick()
        {
            std::lock_guard<std::mutex> lock(m_gridMutex);
            updateGrid();
        }

        void clear()
        {
            std::lock_guard<std::mutex> lock(m_gridMutex);
            m_pCell->release();
        }
    };

    class w_AutopilotHarness : public w_APMavRover
    {
    public:
        void attach(d_MavlinkStream &stream)
        {
            m_pMavStreamin = &stream;
            m_customModeFC = AP_ROVER_MANUAL;
            m_modeFC = apMode_manual;
            m_armFC = apArm_arm;
        }

        void report(int mode, AP_ARM arm)
        {
            m_customModeFC = mode;
            m_armFC = arm;
        }

        int requestedMode() const
        {
            return m_customMode;
        }

        AP_ARM requestedArm() const
        {
            return m_arm;
        }
    };

    class w_RoverHarness : public w_APRoverLiDAR
    {
    public:
        using w_APRoverLiDAR::updateCtrl;
        using w_APRoverLiDAR::updateDrive;
        using w_APRoverLiDAR::onPause;

        void attach(w_AutopilotHarness &autopilot, w_GridHarness &grid, w_GeoFence &fence)
        {
            m_pAP = &autopilot;
            m_pOctGrid = &grid;
            m_pGfence = &fence;
        }

        void command(const json &command)
        {
            jsonCmd(command, nullptr);
        }

        float steer() const
        {
            return m_steer;
        }

        float speed() const
        {
            return m_speed;
        }

        AP_LIDAR_MODE mode() const
        {
            return m_dMode;
        }

        bool cutter() const
        {
            return m_bServoON;
        }

        void expireManual()
        {
            m_tLastBtn = getTns() - m_tOutBtn - 1;
        }
    };

    struct Fixture
    {
        explicit Fixture(double turn = 60, bool emergencyActiveLow = false,
                         bool bumperActiveLow = false)
        {
            m_cfg.setJson({
                {"stream", {{"class", "d_MavlinkStream"}}},
                {"autopilot", {{"class", "w_APMavRover"}}},
                {"grid",
                 {{"class", "w_OctreeGridPCL"},
                  {"nMaxLevel", 1},
                  {"dTexpireCell", kNsPerSec},
                  {"vSelectedCells", {"00000000000000000000000000000000"}}}},
                {"fence",
                 {{"class", "w_GeoFence"},
                  {"type", GeoFencePolygon},
                  {"estD", 2},
                  {"vPolygon",
                   {{-0.001, -0.001}, {-0.001, 0.001}, {0.001, 0.001}, {0.001, -0.001}}}}},
                {"rover",
                 {{"class", "w_APRoverLiDAR"},
                  {"bumperTurnDeg", turn},
                  {"hdgToleranceDeg", 5},
                  {"tOutBtn", kNsPerSec},
                  {"speedGo", 0.3},
                  {"steerTurn", 0.4},
                  {"octGridOccu", 2},
                  {"bEmergencyActiveLow", emergencyActiveLow},
                  {"bBumperActiveLow", bumperActiveLow}}},
            });
            auto &config = *m_cfg.getJson();
            auto load = [this, &config](Base &object, const char *name)
            {
                object.setName(name);
                object.setConfig(&m_cfg, &config[name]);
                assert(object.loadConfig());
            };
            load(m_stream, "stream");
            load(m_autopilot, "autopilot");
            load(m_grid, "grid");
            load(m_fence, "fence");
            load(m_rover, "rover");
            m_autopilot.attach(m_stream);
            m_rover.attach(m_autopilot, m_grid, m_fence);
            position(0);
            buttons((emergencyActiveLow ? 1 : 0) | (bumperActiveLow ? 2 : 0));
        }

        void position(double heading, double lat = 0, double lon = 0)
        {
            mavlink_global_position_int_t position{};
            position.lat = std::lround(lat * 1e7);
            position.lon = std::lround(lon * 1e7);
            position.hdg = std::lround(heading * 100);
            mavlink_message_t message{};
            mavlink_msg_global_position_int_encode(1, 1, &message, &position);
            assert(m_stream.decode(message));
        }

        void buttons(uint8_t state)
        {
            mavlink_button_change_t button{};
            button.state = state;
            mavlink_message_t message{};
            mavlink_msg_button_change_encode(1, 1, &message, &button);
            assert(m_stream.decode(message));
        }

        void start()
        {
            m_rover.command({{"cmd", "startAuto"}});
            assert(m_rover.updateCtrl());
            assert(m_rover.mode() == apLiDAR_modeAuto);
        }

        JsonCfg m_cfg;
        d_MavlinkStream m_stream;
        w_AutopilotHarness m_autopilot;
        w_GridHarness m_grid;
        w_GeoFence m_fence;
        w_RoverHarness m_rover;
    };

    void testSelectedOccupancy()
    {
        Fixture fixture;
        assert(!fixture.m_grid.bSelectedOccupied(2));
        fixture.m_grid.add(2);
        assert(!fixture.m_grid.bSelectedOccupied(2)); // Strictly over the configured threshold.
        fixture.m_grid.add(1);
        assert(fixture.m_grid.bSelectedOccupied(
            2)); // Default windows pass counts through immediately.

        (*fixture.m_cfg.getJson())["grid"]["nWfilMed"] = 3;
        (*fixture.m_cfg.getJson())["grid"]["nWfilAvr"] = 2;
        assert(fixture.m_grid.loadConfig());
        fixture.m_grid.add(2);
        fixture.m_grid.add(1);
        assert(!fixture.m_grid.bSelectedOccupied(2)); // The average still holds the earlier count.
        fixture.m_grid.tick();
        assert(fixture.m_grid.bSelectedOccupied(2)); // Independent of the viewer's zero cell cap.
        fixture.m_grid.clear();
        fixture.m_grid.add(3, getTns() - 2 * kNsPerSec);
        assert(
            !fixture.m_grid.bSelectedOccupied(2)); // Ignore stale cells before the next grid sweep.
    }

    void testManualAndStop()
    {
        Fixture fixture;
        for (const char *button : {"F", "B", "L", "R"})
        {
            fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", button}});
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeManual);
            if (*button == 'F')
            {
                assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
            }
            if (*button == 'B')
            {
                assert(fixture.m_rover.speed() < 0 && fixture.m_rover.steer() == 0);
            }
            if (*button == 'L')
            {
                assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() < 0);
            }
            if (*button == 'R')
            {
                assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() > 0);
            }
        }
        fixture.m_rover.expireManual();
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0 &&
               fixture.m_rover.steer() == 0);
        fixture.start();
        assert(fixture.m_rover.speed() > 0);
        fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "S"}});
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0 &&
               fixture.m_rover.steer() == 0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0 &&
               fixture.m_rover.steer() == 0);
        fixture.start(); // STOP's old button state must not override an explicit Auto request.
        assert(fixture.m_rover.speed() > 0);
    }

    void testObstacle()
    {
        Fixture fixture;
        fixture.start();
        assert(fixture.m_rover.speed() > 0);
        fixture.m_grid.add(3);
        assert(fixture.m_rover.updateCtrl());
        const float steer = fixture.m_rover.steer();
        assert(steer != 0 && fixture.m_rover.speed() == 0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.steer() == steer && fixture.m_rover.speed() == 0);
        fixture.m_grid.clear();
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
    }

    void testEmergency()
    {
        Fixture fixture;
        fixture.start();
        fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(fixture.m_rover.cutter());
        fixture.buttons(1); // Emergency is bit 0; bumper is bit 1.
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        fixture.m_rover.command({{"cmd", "startAuto"}});
        fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
        fixture.m_rover.updateDrive();
        vector<mavlink_message_t> messages;
        fixture.m_stream.getEncodedMsgs(messages);
        assert(!messages.empty());
        mavlink_rc_channels_override_t rc{};
        mavlink_msg_rc_channels_override_decode(&messages.back(), &rc);
        assert(rc.chan1_raw == 1500 && rc.chan3_raw == 1500 && rc.chan6_raw == 1500);
        fixture.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        fixture.m_autopilot.setArm(apArm_disarm);
        fixture.buttons(0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeManual && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        assert(fixture.m_autopilot.requestedMode() == AP_ROVER_MANUAL);
        fixture.m_autopilot.report(AP_ROVER_MANUAL, apArm_disarm);
        fixture.m_rover.expireManual(); // Idle manual mode must survive an old command timestamp.
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeManual && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        assert(fixture.m_autopilot.requestedArm() == apArm_disarm);

        fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_autopilot.requestedArm() == apArm_arm && fixture.m_rover.speed() == 0);
        fixture.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeManual && fixture.m_rover.speed() > 0);
        fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "S"}});
        assert(
            fixture.m_rover.updateCtrl()); // Reading the released button again must not undo STOP.
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0);
    }

    void testEmergencyDuringManual()
    {
        for (const json &command : {
            json{{"cmd", "ctrlBtn"}, {"btn", "F"}},
            json{{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}}})
        {
            Fixture fixture;
            fixture.m_rover.command(command);
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.speed() > 0);

            fixture.buttons(1);
            fixture.m_rover.command(
                command); // The JSON command handler can observe the press before the worker.
            assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeStandby);

            fixture.buttons(0);
            fixture.m_rover.command(
                {{"cmd", "setServo"},
                 {"bServoON", false}}); // The JSON command handler observes release first.
            assert(fixture.m_rover.mode() == apLiDAR_modeManual);
            fixture.m_rover.expireManual();
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeManual && !fixture.m_rover.cutter());
            // Old movement must stay cleared.
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);

            fixture.m_rover.command(command);
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeManual && fixture.m_rover.speed() > 0);
            fixture.m_rover.expireManual(); // Fresh movement still requires repeated commands.
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeStandby);
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        }
    }

    void testActiveLowEmergency()
    {
        for (const bool bumperActiveLow : {false, true})
        {
            Fixture fixture(60, true, bumperActiveLow);
            const uint8_t idleState = bumperActiveLow ? 3 : 1;
            const uint8_t pressedState = bumperActiveLow ? 2 : 0;
            fixture.start(); // Emergency bit 0 is HIGH while released.
            assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
            fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
            assert(fixture.m_rover.cutter());

            // Emergency bit 0 goes LOW on press; live hardware reports 3 -> 2.
            fixture.buttons(pressedState);
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
            for (const json &command : {
                json{{"cmd", "ctrlBtn"}, {"btn", "F"}},
                json{{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}},
                json{{"cmd", "startAuto"}},
                json{{"cmd", "setServo"}, {"bServoON", true}}})
            {
                fixture.m_rover.command(command);
                assert(fixture.m_rover.updateCtrl());
                assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
                assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
            }

            // BUTTON_CHANGE is event-driven: silence must never release a held emergency.
            fixture.m_stream.get<MavButtonChange>()->updateTstamp(getTns() - 3 * kNsPerSec);
            fixture.m_rover.expireManual();
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);

            fixture.buttons(idleState); // HIGH on release must clear emergency, not assert it.
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeManual && !fixture.m_rover.cutter());
            assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
            fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
            assert(fixture.m_rover.updateCtrl());
            assert(fixture.m_rover.mode() == apLiDAR_modeManual && fixture.m_rover.speed() > 0);
            assert(!fixture.m_rover.cutter());
            fixture.start();
            assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
            assert(!fixture.m_rover.cutter());

            auto &config = (*fixture.m_cfg.getJson())["rover"];
            config.erase("bEmergencyActiveLow");
            config.erase("bBumperActiveLow");
            assert(fixture.m_rover.saveConfig(false));
            assert(config.at("bEmergencyActiveLow") == true);
            assert(config.at("bBumperActiveLow") == bumperActiveLow);
        }
    }

    void testActiveLowBumper()
    {
        Fixture fixture(60, false, true);
        fixture.start(); // Bumper bit 1 is HIGH while released; emergency bit 0 remains LOW.
        assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
        fixture.buttons(0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeAuto);
        assert(fixture.m_rover.speed() < 0 && fixture.m_rover.steer() == 0);
        fixture.buttons(2);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() > 0);
        fixture.position(60);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
    }

    void testBumper()
    {
        for (const double offset : {60., -60., 180., -180.})
        {
            Fixture offsetFixture(offset);
            offsetFixture.position(350);
            offsetFixture.start();
            offsetFixture.buttons(2);
            assert(offsetFixture.m_rover.updateCtrl());
            assert(offsetFixture.m_rover.speed() < 0 && offsetFixture.m_rover.steer() == 0);
            assert(offsetFixture.m_rover.updateCtrl());
            assert(offsetFixture.m_rover.speed() < 0 && offsetFixture.m_rover.steer() == 0);
            offsetFixture.buttons(0);
            assert(offsetFixture.m_rover.updateCtrl());
            assert(offsetFixture.m_rover.speed() == 0 &&
                   offsetFixture.m_rover.steer() * offset > 0);
            const double target = std::fmod(350 + offset + 360, 360);
            offsetFixture.position(target);
            assert(offsetFixture.m_rover.updateCtrl());
            assert(offsetFixture.m_rover.speed() > 0 && offsetFixture.m_rover.steer() == 0);
        }

        Fixture fixture;
        fixture.start();
        fixture.buttons(2);
        assert(fixture.m_rover.updateCtrl());
        fixture.buttons(0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.steer() > 0 && fixture.m_rover.speed() == 0);
        fixture.position(20);
        fixture.buttons(2); // A second contact cancels the turn and backs away again.
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() < 0 && fixture.m_rover.steer() == 0);
        fixture.buttons(0);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() > 0);
        fixture.position(80);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
    }

    void testModeAndArmingGate()
    {
        Fixture fixture;
        fixture.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        fixture.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        assert(fixture.m_autopilot.requestedMode() == AP_ROVER_MANUAL);
        fixture.m_autopilot.report(AP_ROVER_MANUAL, apArm_disarm);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() == 0 && fixture.m_autopilot.requestedArm() == apArm_arm);
        fixture.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() > 0);
        fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        fixture.m_rover.onPause();
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);

        fixture.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        fixture.m_rover.command({{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}});
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        fixture.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(fixture.m_rover.updateCtrl());
        assert(
            std::fabs(fixture.m_rover.speed() - 0.5) < 1e-6 &&
               std::fabs(fixture.m_rover.steer() + 0.2) < 1e-6);
    }

    void testWorkerStop()
    {
        Fixture fixture;
        fixture.start();
        fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(fixture.m_rover.start());
        fixture.m_rover.stop(); // Joins before checking state and the final transmitted override.
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);
        vector<mavlink_message_t> messages;
        fixture.m_stream.getEncodedMsgs(messages);
        assert(!messages.empty());
        mavlink_rc_channels_override_t rc{};
        mavlink_msg_rc_channels_override_decode(&messages.back(), &rc);
        assert(rc.chan1_raw == 1500 && rc.chan3_raw == 1500 && rc.chan6_raw == 1500);
    }

    void testFenceTurns()
    {
        // North boundary; NE must reflect towards SE, NW towards SW.
        for (double heading : {45., 315.})
        {
            Fixture turnFixture;
            turnFixture.position(heading, 0.000995, 0);
            turnFixture.start();
            assert(turnFixture.m_rover.speed() == 0);
            if (heading == 45)
            {
                assert(turnFixture.m_rover.steer() > 0);
            }
            else
            {
                assert(turnFixture.m_rover.steer() < 0);
            }
            turnFixture.position(heading == 45 ? 135 : 225, 0.000995, 0);
            assert(turnFixture.m_rover.updateCtrl());
            assert(turnFixture.m_rover.speed() > 0 && turnFixture.m_rover.steer() == 0);
        }

        Fixture fixture;
        fixture.position(315, 0.000995, 0);
        fixture.m_grid.add(3);
        fixture.start();
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() < 0);
        fixture.position(270, 0.000995, 0);
        assert(fixture.m_rover.updateCtrl());
        // Keep the fence-selected direction while LiDAR still blocks the path.
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() < 0);
        fixture.m_grid.clear();
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.speed() > 0 && fixture.m_rover.steer() == 0);
    }

    void testInvalidNavigationStopsAuto()
    {
        Fixture fixture;
        fixture.start();
        fixture.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        // 65535 is MAVLink's unknown heading marker, not a valid bearing.
        fixture.position(655.35);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && !fixture.m_rover.cutter());
        assert(fixture.m_rover.speed() == 0 && fixture.m_rover.steer() == 0);

        fixture.position(0);
        fixture.start();
        fixture.m_stream.get<MavGlobalPositionINT>()->updateTstamp(getTns() - 3 * kNsPerSec);
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0);

        fixture.position(0);
        fixture.m_fence.setPolygon({});
        fixture.m_rover.command({{"cmd", "startAuto"}});
        assert(fixture.m_rover.updateCtrl());
        assert(fixture.m_rover.mode() == apLiDAR_modeStandby && fixture.m_rover.speed() == 0);
    }

#if defined(USE_SCEPTER_SDK) && defined(USE_WSSERVER) && defined(WITH_NET)
    void loadSample(const string &path, InstanceMgr &instances)
    {
        assert(instances.loadJsonFiles(path));
        assert(instances.createAll());
        assert(instances.addExternalModule(new w_APRoverLiDAR(), "apRover"));
        assert(instances.initAll());
        assert(instances.linkAll());
        for (const char *name : {"apRover", "scepter", "octGridPCL", "octGrid", "geoFence",
                                 "viewer", "scepterViewer", "jsonCmd"})
        {
            assert(instances.findModule(name));
        }
        // No startAll(): this test must neither connect devices nor open network listeners.
    }
#endif

    void testSampleConfigPersistence(const string &path)
    {
#if defined(USE_SCEPTER_SDK) && defined(USE_WSSERVER) && defined(WITH_NET)
        JsonCfg source;
        assert(source.readFromFile("samples/APRoverLiDAR/APRoverLiDAR.json"));
        // Console initialization alone enters curses; all application modules remain enabled.
        (*source.getJson())["console"]["bON"] = false;
        assert(source.saveToFile(path));

        const string rootID = "00000000000000000000000000000000";
        {
            InstanceMgr instances;
            loadSample(path, instances);
            auto *grid = static_cast<w_SelectableOctGridPCL *>(instances.findModule("octGrid"));
            auto *backend = static_cast<w_OctreeGridPCL *>(instances.findModule("octGridPCL"));
            auto *scepter = static_cast<w_Scepter *>(instances.findModule("scepter"));
            const json before = *instances.findJsonCfg("apRover")->getJson();
            json selection = {{"cmd", "setCellSelection"}, {"cellIDs", {rootID}},
                              {"nMaxLevel", before["octGridPCL"]["nMaxLevel"]}};
            for (const char *key : {"vPorigin", "vRootCellSize"})
            {
                selection[key] = json::array();
                for (const auto &coordinate : before["octGridPCL"][key])
                {
                    selection[key].push_back(coordinate.dump());
                }
            }
            grid->jsonCmd(selection, nullptr); // Same native handler used by the grid viewer.
            assert(backend->getSelectedCells().size() == 1);
            assert(*instances.findJsonCfg("apRover")->getJson() ==
                   before); // Apply leaves launch JSON untouched.
            auto controls = scepter->getCamCtrl();
            controls.m_confidenceFilter.threshold = 17;
            assert(scepter->setCamCtrl(
                controls)); // Applies cached controls while the device is closed.
            assert(scepter->saveConfig(true));

            JsonCfg saved;
            assert(saved.readFromFile(path));
            // Saving another module must not accidentally persist an applied grid edit.
            assert((*saved.getJson())["octGridPCL"] == before["octGridPCL"]);
            assert((*saved.getJson())["octGrid"] == before["octGrid"]);
            grid->jsonCmd({{"cmd", "saveConfig"}}, nullptr);
            assert(saved.readFromFile(path));
            const json &after = *saved.getJson();
            assert(after["octGridPCL"]["vSelectedCells"] == json::array({rootID}));
            assert(after["scepter"]["scConfidenceFilterThreshold"] == 17);
            for (auto it = before.begin(); it != before.end(); ++it)
            {
                if (it.key() != "scepter" && it.key() != "octGrid" && it.key() != "octGridPCL")
                {
                    assert(after.at(it.key()) == it.value());
                }
            }
        }
        {
            InstanceMgr reloaded;
            loadSample(path, reloaded);
            auto *backend = static_cast<w_OctreeGridPCL *>(reloaded.findModule("octGridPCL"));
            auto *scepter = static_cast<w_Scepter *>(reloaded.findModule("scepter"));
            assert(backend->getSelectedCells().size() == 1);
            assert(scepter->getCamCtrl().m_confidenceFilter.threshold == 17);
        }
#else
        std::cout
            << "Sample configuration persistence requires Scepter, WebSocket, and HTTP modules\n";
#endif
    }

}

int main(int argc, char **argv)
{
    assert(argc == 2);
    testSelectedOccupancy();
    testManualAndStop();
    testObstacle();
    testEmergency();
    testEmergencyDuringManual();
    testActiveLowEmergency();
    testActiveLowBumper();
    testBumper();
    testModeAndArmingGate();
    testWorkerStop();
    testFenceTurns();
    testInvalidNavigationStopsAuto();
    testSampleConfigPersistence(argv[1]);
    std::cout << "APRover LiDAR regressions passed\n";
}
