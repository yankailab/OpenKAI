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
        Fixture f;
        assert(!f.m_grid.bSelectedOccupied(2));
        f.m_grid.add(2);
        assert(!f.m_grid.bSelectedOccupied(2)); // Strictly over the configured threshold.
        f.m_grid.add(1);
        assert(f.m_grid.bSelectedOccupied(2)); // Default windows pass counts through immediately.

        (*f.m_cfg.getJson())["grid"]["nWfilMed"] = 3;
        (*f.m_cfg.getJson())["grid"]["nWfilAvr"] = 2;
        assert(f.m_grid.loadConfig());
        f.m_grid.add(2);
        f.m_grid.add(1);
        assert(!f.m_grid.bSelectedOccupied(2)); // The average still holds the earlier count.
        f.m_grid.tick();
        assert(f.m_grid.bSelectedOccupied(2)); // Independent of the viewer's zero cell cap.
        f.m_grid.clear();
        f.m_grid.add(3, getTns() - 2 * kNsPerSec);
        assert(!f.m_grid.bSelectedOccupied(2)); // Ignore stale cells before the next grid sweep.
    }

    void testManualAndStop()
    {
        Fixture f;
        for (const char *button : {"F", "B", "L", "R"})
        {
            f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", button}});
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeManual);
            if (*button == 'F')
            {
                assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
            }
            if (*button == 'B')
            {
                assert(f.m_rover.speed() < 0 && f.m_rover.steer() == 0);
            }
            if (*button == 'L')
            {
                assert(f.m_rover.speed() == 0 && f.m_rover.steer() < 0);
            }
            if (*button == 'R')
            {
                assert(f.m_rover.speed() == 0 && f.m_rover.steer() > 0);
            }
        }
        f.m_rover.expireManual();
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0 &&
               f.m_rover.steer() == 0);
        f.start();
        assert(f.m_rover.speed() > 0);
        f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "S"}});
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0 &&
               f.m_rover.steer() == 0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0 &&
               f.m_rover.steer() == 0);
        f.start(); // STOP's old button state must not override an explicit Auto request.
        assert(f.m_rover.speed() > 0);
    }

    void testObstacle()
    {
        Fixture f;
        f.start();
        assert(f.m_rover.speed() > 0);
        f.m_grid.add(3);
        assert(f.m_rover.updateCtrl());
        const float steer = f.m_rover.steer();
        assert(steer != 0 && f.m_rover.speed() == 0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.steer() == steer && f.m_rover.speed() == 0);
        f.m_grid.clear();
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
    }

    void testEmergency()
    {
        Fixture f;
        f.start();
        f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(f.m_rover.cutter());
        f.buttons(1); // Emergency is bit 0; bumper is bit 1.
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        f.m_rover.command({{"cmd", "startAuto"}});
        f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
        f.m_rover.updateDrive();
        vector<mavlink_message_t> messages;
        f.m_stream.getEncodedMsgs(messages);
        assert(!messages.empty());
        mavlink_rc_channels_override_t rc{};
        mavlink_msg_rc_channels_override_decode(&messages.back(), &rc);
        assert(rc.chan1_raw == 1500 && rc.chan3_raw == 1500 && rc.chan6_raw == 1500);
        f.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        f.m_autopilot.setArm(apArm_disarm);
        f.buttons(0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeManual && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        assert(f.m_autopilot.requestedMode() == AP_ROVER_MANUAL);
        f.m_autopilot.report(AP_ROVER_MANUAL, apArm_disarm);
        f.m_rover.expireManual(); // Idle manual mode must survive an old command timestamp.
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeManual && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        assert(f.m_autopilot.requestedArm() == apArm_disarm);

        f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
        assert(f.m_rover.updateCtrl());
        assert(f.m_autopilot.requestedArm() == apArm_arm && f.m_rover.speed() == 0);
        f.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeManual && f.m_rover.speed() > 0);
        f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "S"}});
        assert(f.m_rover.updateCtrl()); // Reading the released button again must not undo STOP.
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0);
    }

    void testEmergencyDuringManual()
    {
        for (const json &command : {
        json{{"cmd", "ctrlBtn"}, {"btn", "F"}},
              json{{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}}})
        {
            Fixture f;
            f.m_rover.command(command);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() > 0);

            f.buttons(1);
            f.m_rover.command(
                command); // The JSON command handler can observe the press before the worker.
            assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeStandby);

            f.buttons(0);
            f.m_rover.command(
                {{"cmd", "setServo"},
                 {"bServoON", false}}); // The JSON command handler observes release first.
            assert(f.m_rover.mode() == apLiDAR_modeManual);
            f.m_rover.expireManual();
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeManual && !f.m_rover.cutter());
            // Old movement must stay cleared.
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);

            f.m_rover.command(command);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeManual && f.m_rover.speed() > 0);
            f.m_rover.expireManual(); // Fresh movement still requires repeated commands.
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeStandby);
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        }
    }

    void testActiveLowEmergency()
    {
        for (const bool bumperActiveLow : {false, true})
        {
            Fixture f(60, true, bumperActiveLow);
            const uint8_t idleState = bumperActiveLow ? 3 : 1;
            const uint8_t pressedState = bumperActiveLow ? 2 : 0;
            f.start(); // Emergency bit 0 is HIGH while released.
            assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
            f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
            assert(f.m_rover.cutter());

            // Emergency bit 0 goes LOW on press; live hardware reports 3 -> 2.
            f.buttons(pressedState);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
            for (const json &command : {
            json{{"cmd", "ctrlBtn"}, {"btn", "F"}},
                  json{{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}},
                  json{{"cmd", "startAuto"}},
            json{{"cmd", "setServo"}, {"bServoON", true}}})
            {
                f.m_rover.command(command);
                assert(f.m_rover.updateCtrl());
                assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
                assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
            }

        // BUTTON_CHANGE is event-driven: silence must never release a held emergency.
            f.m_stream.get<MavButtonChange>()->updateTstamp(getTns() - 3 * kNsPerSec);
            f.m_rover.expireManual();
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);

            f.buttons(idleState); // HIGH on release must clear emergency, not assert it.
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeManual && !f.m_rover.cutter());
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
            f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.mode() == apLiDAR_modeManual && f.m_rover.speed() > 0);
            assert(!f.m_rover.cutter());
            f.start();
            assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
            assert(!f.m_rover.cutter());

            auto &config = (*f.m_cfg.getJson())["rover"];
            config.erase("bEmergencyActiveLow");
            config.erase("bBumperActiveLow");
            assert(f.m_rover.saveConfig(false));
            assert(config.at("bEmergencyActiveLow") == true);
            assert(config.at("bBumperActiveLow") == bumperActiveLow);
        }
    }

    void testActiveLowBumper()
    {
        Fixture f(60, false, true);
        f.start(); // Bumper bit 1 is HIGH while released; emergency bit 0 remains LOW.
        assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
        f.buttons(0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeAuto);
        assert(f.m_rover.speed() < 0 && f.m_rover.steer() == 0);
        f.buttons(2);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() > 0);
        f.position(60);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
    }

    void testBumper()
    {
        for (const double offset : {60., -60., 180., -180.})
        {
            Fixture f(offset);
            f.position(350);
            f.start();
            f.buttons(2);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() < 0 && f.m_rover.steer() == 0);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() < 0 && f.m_rover.steer() == 0);
            f.buttons(0);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() == 0 && f.m_rover.steer() * offset > 0);
            const double target = std::fmod(350 + offset + 360, 360);
            f.position(target);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
        }

        Fixture f;
        f.start();
        f.buttons(2);
        assert(f.m_rover.updateCtrl());
        f.buttons(0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.steer() > 0 && f.m_rover.speed() == 0);
        f.position(20);
        f.buttons(2); // A second contact cancels the turn and backs away again.
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() < 0 && f.m_rover.steer() == 0);
        f.buttons(0);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() > 0);
        f.position(80);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
    }

    void testModeAndArmingGate()
    {
        Fixture f;
        f.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        f.m_rover.command({{"cmd", "ctrlBtn"}, {"btn", "F"}});
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        assert(f.m_autopilot.requestedMode() == AP_ROVER_MANUAL);
        f.m_autopilot.report(AP_ROVER_MANUAL, apArm_disarm);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() == 0 && f.m_autopilot.requestedArm() == apArm_arm);
        f.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() > 0);
        f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        f.m_rover.onPause();
        assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);

        f.m_autopilot.report(AP_ROVER_HOLD, apArm_disarm);
        f.m_rover.command({{"cmd", "setSteerSpeed"}, {"steer", -0.2}, {"speed", 0.5}});
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        f.m_autopilot.report(AP_ROVER_MANUAL, apArm_arm);
        assert(f.m_rover.updateCtrl());
        assert(
            std::fabs(f.m_rover.speed() - 0.5) < 1e-6 && std::fabs(f.m_rover.steer() + 0.2) < 1e-6);
    }

    void testWorkerStop()
    {
        Fixture f;
        f.start();
        f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
        assert(f.m_rover.start());
        f.m_rover.stop(); // Joins before checking state and the final transmitted override.
        assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);
        vector<mavlink_message_t> messages;
        f.m_stream.getEncodedMsgs(messages);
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
            Fixture f;
            f.position(heading, 0.000995, 0);
            f.start();
            assert(f.m_rover.speed() == 0);
            if (heading == 45)
            {
                assert(f.m_rover.steer() > 0);
            }
            else
            {
                assert(f.m_rover.steer() < 0);
            }
            f.position(heading == 45 ? 135 : 225, 0.000995, 0);
            assert(f.m_rover.updateCtrl());
            assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
        }

        Fixture f;
        f.position(315, 0.000995, 0);
        f.m_grid.add(3);
        f.start();
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() < 0);
        f.position(270, 0.000995, 0);
        assert(f.m_rover.updateCtrl());
    // Keep the fence-selected direction while LiDAR still blocks the path.
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() < 0);
        f.m_grid.clear();
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.speed() > 0 && f.m_rover.steer() == 0);
    }

    void testInvalidNavigationStopsAuto()
    {
        Fixture f;
        f.start();
        f.m_rover.command({{"cmd", "setServo"}, {"bServoON", true}});
    // 65535 is MAVLink's unknown heading marker, not a valid bearing.
        f.position(655.35);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && !f.m_rover.cutter());
        assert(f.m_rover.speed() == 0 && f.m_rover.steer() == 0);

        f.position(0);
        f.start();
        f.m_stream.get<MavGlobalPositionINT>()->updateTstamp(getTns() - 3 * kNsPerSec);
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0);

        f.position(0);
        f.m_fence.setPolygon({});
        f.m_rover.command({{"cmd", "startAuto"}});
        assert(f.m_rover.updateCtrl());
        assert(f.m_rover.mode() == apLiDAR_modeStandby && f.m_rover.speed() == 0);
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
        std::cout << "Sample configuration persistence requires Scepter, WebSocket, and HTTP modules\n";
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
