#include "../../src/Universe/Grid/w_SelectableOctGridPCL.h"
#include "../../src/Protocol/w_JSONBase.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <limits>
#include <unistd.h>

void testOctreeGridBase();

namespace
{
    using namespace kai;

    UUID128 idForPath(const vector<unsigned> &path)
    {
        UUID128 id(path.size());
        // Assign each path bit independently to exercise UUID word-boundary handling.
        for (size_t level = 0; level < path.size(); ++level)
        {
            for (unsigned bit = 0; bit < 3; ++bit)
            {
                if (path[level] & (1u << bit))
                {
                    const unsigned offset = 123 - 3 * level + bit;
                    id.m_uint64[offset / 64] |= static_cast<uint64_t>(1) << (offset % 64);
                }
            }
        }
        return id;
    }

    bool sameID(const UUID128 &left, const UUID128 &right)
    {
        return left.m_uint64[0] == right.m_uint64[0] && left.m_uint64[1] == right.m_uint64[1];
    }

    string idHex(const UUID128 &id)
    {
        constexpr char kDigits[] = "0123456789abcdef";
        SELECTABLE_OCTGRID_CELL cell;
        cell.setID(id);
        string result;
        for (const uint8_t byte : cell.m_id)
        {
            result += kDigits[byte >> 4];
            result += kDigits[byte & 15];
        }
        return result;
    }

    class w_BackendHarness : public w_OctreeGridPCL
    {
    public:
        void attach(d_PCLFrame &frame)
        {
            m_vPointInputs.push_back({&frame, 0});
        }

        void tick()
        {
            updateGrid();
        }

        static void ageCell(uint64_t stamp, OCTGRID_CELL<OCTGRID_CELL_PCL> *cell)
        {
            if (!cell)
            {
                return;
            }
            if (auto *value = cell->getT())
            {
                value->m_tStamp = stamp;
            }
            for (unsigned i = 0; i < kOctants; ++i)
            {
                ageCell(stamp, cell->getChild(i));
            }
        }

        void ageCells(uint64_t stamp)
        {
            ageCell(stamp, m_pCell);
        }
    };

    class w_GridHarness : public w_SelectableOctGridPCL
    {
    public:
        void attach(w_OctreeGridPCL &grid)
        {
            m_pOGPCL = &grid;
        }

        void tick()
        {
            updateDrawAssets();
        }
    };

    struct Fixture
    {
        explicit Fixture(json settings, bool persist = false)
        {
            json editor = {{"class", "w_SelectableOctGridPCL"}, {"w_OctreeGridPCL", "grid"}};
            for (const char *key : {"nMaxCells", "nPminBuild", "vColCellOcc"})
            {
                if (settings.contains(key))
                {
                    editor[key] = settings[key];
                }
                settings.erase(key);
            }
            settings["class"] = "w_OctreeGridPCL";
            m_config.setJson({{"grid", std::move(settings)}, {"editor", std::move(editor)}});
            if (persist)
            {
                char path[] = "/tmp/openkai-grid-config-XXXXXX";
                const int fd = mkstemp(path);
                assert(fd >= 0);
                close(fd);
                m_configPath = path;
                assert(m_config.saveToFile(m_configPath) && m_config.readFromFile(m_configPath));
            }
            m_backend.setName("grid");
            m_backend.setConfig(&m_config, &(*m_config.getJson())["grid"]);
            assert(m_backend.loadConfig());
            m_backend.attach(m_input);
            m_grid.setName("editor");
            m_grid.setConfig(&m_config, &(*m_config.getJson())["editor"]);
            assert(m_grid.loadConfig());
            m_grid.attach(m_backend);
            m_grid.tick();
        }

        ~Fixture()
        {
            if (!m_configPath.empty())
            {
                std::remove(m_configPath.c_str());
            }
        }

        void publish(vector<GEOMETRY_POINT> points)
        {
            const auto stamp = getTns();
            for (auto &point : points)
            {
                point.m_tStamp = stamp;
            }
            m_input.set(points, stamp);
            tick();
        }

        void tick()
        {
            m_backend.tick();
            m_grid.tick();
        }

        JsonCfg m_config;
        w_BackendHarness m_backend;
        w_GridHarness m_grid;
        d_PCLFrame m_input;
        string m_configPath;
    };

    class w_GridReplyTransport : public w_JSONBase
    {
    public:
        bool sendJson(const json &reply) override
        {
            m_replies.push_back(reply);
            return true;
        }

        vector<json> m_replies;
    };

    json gridCommand(w_GridHarness &grid, json command)
    {
        w_GridReplyTransport transport;
        command["module"] = "editor";
        command["requestId"] = "grid-test";
        grid.jsonCmd(command, &transport);
        assert(transport.m_replies.size() == 1);
        const json reply = transport.m_replies.front();
        assert(reply.at("cmd") == command.at("cmd") && reply.at("module") == "editor");
        assert(reply.at("requestId") == "grid-test");
        return reply;
    }

    json gridConfig(w_GridHarness &grid)
    {
        json reply = gridCommand(grid, {{"cmd", "getGridConfig"}});
        assert(reply.at("bSuccess") == true);
        for (const char *key : {"cmd", "module", "requestId", "bSuccess"})
        {
            reply.erase(key);
        }
        return reply;
    }

    json setGridConfig(w_GridHarness &grid, json config)
    {
        config["cmd"] = "setGridConfig";
        return gridCommand(grid, std::move(config));
    }

    json cellSelection(w_GridHarness &grid)
    {
        json reply = gridCommand(grid, {{"cmd", "getCellSelection"}});
        assert(reply.at("bSuccess") == true);
        assert(reply.at("tStamp").is_string() && std::stoull(reply.at("tStamp").get<string>()) > 0);
        for (const char *key : {"cmd", "module", "requestId", "bSuccess", "tStamp"})
        {
            reply.erase(key);
        }
        return reply;
    }

    json setCellSelection(w_GridHarness &grid, json selection)
    {
        selection["cmd"] = "setCellSelection";
        return gridCommand(grid, std::move(selection));
    }

    json storedConfig(const Fixture &fixture)
    {
        JsonCfg saved;
        assert(saved.readFromFile(fixture.m_configPath));
        const json &backend = saved.getJson()->at("grid");
        const json &editor = saved.getJson()->at("editor");
        assert(!editor.contains("vSelectedCells") && !editor.contains("nMaxLevel"));
        assert(!backend.contains("nMaxCells") && !backend.contains("nPminBuild"));
        json settings = backend;
        for (const char *key : {"nMaxCells", "nPminBuild", "vColCellOcc"})
        {
            if (editor.contains(key))
            {
                settings[key] = editor[key];
            }
        }
        return settings;
    }

    void testCountsColorsAndPaths()
    {
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0}});
        vector<GEOMETRY_POINT> points;
        for (unsigned octant = 0; octant < 8; ++octant)
        {
            const Vector3f position((octant & 4) ? 1.5f : -1.5f,
                                    (octant & 2) ? 1.5f : -1.5f,
                                    (octant & 1) ? 1.5f : -1.5f);
            points.push_back({position, {1, 0, 0}, 0});
            points.push_back({position, {0, 0, 1}, 0});
        }
        fixture.publish(points);
        const auto *root = fixture.m_backend.getCell(UUID128(0));
        assert(root && root->getT()->m_nP == 16);
        assert((root->getT()->m_vC - Vector4f(.5f, 0, .5f, 1)).norm() < 1e-6f);
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 17); // Root, eight parents, eight leaves.
        for (unsigned octant = 0; octant < 8; ++octant)
        {
            const auto &position = points[octant * 2].m_vP;
            const auto *leaf = fixture.m_backend.getCell(position);
            assert(leaf && leaf->getT()->m_nP == 2 &&
                   fixture.m_backend.getCell(leaf->m_id) == leaf);
            assert(leaf->m_id.m_uint64[0] == 2);
            assert(leaf->m_id.m_uint64[1] ==
                   (static_cast<uint64_t>(octant) << 59 | static_cast<uint64_t>(octant) << 56));
            assert((leaf->getT()->m_vC - Vector4f(.5f, 0, .5f, 1)).norm() < 1e-6f);
            std::array<float, 3> center;
            std::array<float, 3> size;
            assert(octgridCellBox(snapshot.m_header, leaf->m_id, center, size));
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                assert(center[axis] == position[axis] && size[axis] == 1);
            }
        }

        fixture.tick();
        assert(fixture.m_backend.getCell(UUID128(0))->getT()->m_nP ==
               16); // No recount of an unchanged frame.
        fixture.publish({{points.front().m_vP, {0, 1, 0}, 0}});
        const auto *leaf = fixture.m_backend.getCell(points.front().m_vP);
        assert(leaf && leaf->getT()->m_nP == 3);
        assert((leaf->getT()->m_vC - Vector4f(1.f / 3, 1.f / 3, 1.f / 3, 1)).norm() < 1e-6f);
        assert(!fixture.m_backend.addCellPoint({{2.01f, 0, 0}, {1, 1, 1}, getTns()}, getTns()));
        assert(fixture.m_backend.getCell(UUID128(0))->getT()->m_nP == 17);
    }

    void testSingleSampleFilters()
    {
        Median<int> median;
        Average<int64_t> average;
        assert(median.init(3) && average.init(3));
        for (int value : {2, 8, 5})
        {
            median.update(value);
            average.update(value);
        }
        assert(median.get() == 5 && average.get() == 5);

        for (int window : {1, 0, -1})
        {
            assert(median.init(window) && average.init(window));
            for (int value : {9, 1, -7, INT32_MAX})
            {
                assert(median.update(value) == value && median.get() == value);
                assert(average.update(value) == value && average.get() == value);
            }
            median.reset();
            average.reset();
            assert(median.get() == 0 && average.get() == 0);
            assert(median.update(4) == 4 && average.update(4) == 4);
        }

        // Re-enabling smoothing starts with fresh histories, including window 2.
        assert(median.init(2) && average.init(2));
        assert(median.update(8) == 8 && average.update(8) == 8);
        assert(median.update(2) == 8 && average.update(2) == 5);
        assert(median.update(4) == 4 && average.update(4) == 3);
    }

    void testPointFilterBypass()
    {
        const GEOMETRY_POINT point = {{1, 1, 1}, {1, 0, 0}, 0};
        const json windows[] = {
            json::object(), {{"nWfilMed", 1}, {"nWfilAvr", 3}},
            {{"nWfilMed", 3}, {"nWfilAvr", 1}}};
        constexpr int kExpected[][3] = {{2, 8, 20}, {2, 5, 10}, {2, 8, 8}};
        for (size_t mode = 0; mode < std::size(windows); ++mode)
        {
            json settings = windows[mode];
            settings["nMaxLevel"] = 0;
            settings["vSelectedCells"] = {idHex(UUID128(0))};
            Fixture settingsFixture(settings);
            constexpr int kAdded[] = {2, 6, 12};
            for (size_t i = 0; i < std::size(kAdded); ++i)
            {
                settingsFixture.publish(vector<GEOMETRY_POINT>(kAdded[i], point));
                assert(settingsFixture.m_backend.getCell(UUID128(0))->getT()->m_nPfiltered ==
                       kExpected[mode][i]);
                assert(settingsFixture.m_backend.bSelectedOccupied(7) == (kExpected[mode][i] > 7));
            }
            assert(settingsFixture.m_backend.saveConfig(false));
            const json &saved = settingsFixture.m_config.getJson()->at("grid");
            assert(saved.at("nWfilMed") == windows[mode].value("nWfilMed", 1));
            assert(saved.at("nWfilAvr") == windows[mode].value("nWfilAvr", 1));
        }
    }

    void testPointFilterWindowsAndOccupancy()
    {
        const UUID128 leafID = idForPath({7, 7});
        const GEOMETRY_POINT point = {{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0};
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 21},
                   {"nWfilMed", 5}, {"nWfilAvr", 3}, {"vSelectedCells", {idHex(leafID)}}}, true);
        constexpr int kCounts[] = {2, 8, 20, 26, 32, 38};
        constexpr int kFiltered[] = {2, 5, 10, 18, 22, 24};
        int previous = 0;
        for (size_t caseIdx = 0; caseIdx < std::size(kCounts); ++caseIdx)
        {
            fixture.publish(vector<GEOMETRY_POINT>(kCounts[caseIdx] - previous, point));
            previous = kCounts[caseIdx];
            for (int level = 0; level <= 2; ++level)
            {
                const auto *cell = fixture.m_backend.getCell(point.m_vP, level);
                assert(cell && cell->getT()->m_nP == kCounts[caseIdx]);
                assert(cell->getT()->m_nPfiltered == kFiltered[caseIdx]);
            }
            assert(fixture.m_backend.bSelectedOccupied(21) == (kFiltered[caseIdx] > 21));
            // Exclusive threshold.
            assert(!fixture.m_backend.bSelectedOccupied(kFiltered[caseIdx]));
            SELECTABLE_OCTGRID_CELLS snapshot;
            assert(fixture.m_grid.get(&snapshot) == (kFiltered[caseIdx] > 21 ? 3 : 0));
            fixture.m_grid.tick(); // Publishing alone must not advance the time window.
            assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == kFiltered[caseIdx]);
        }
        fixture.tick(); // Unchanged input still advances filters once per backend update.
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == 26);
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nP == 38);
        for (int i = 0; i < 5; ++i)
        {
            fixture.tick();
        }
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == 38);

        assert(fixture.m_backend.saveConfig(true));
        const json saved = storedConfig(fixture);
        assert(saved.at("nWfilMed") == 5 && saved.at("nWfilAvr") == 3);
        assert(
            fixture.m_backend.loadConfig()); // Reload recreates cells with fresh filter histories.
        fixture.publish({point, point});
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == 2);
        fixture.publish(vector<GEOMETRY_POINT>(6, point));
        fixture.publish(vector<GEOMETRY_POINT>(12, point));
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == 10);

        Fixture minimum({{"nWfilMed", -1}, {"nWfilAvr", 0}});
        assert(minimum.m_backend.saveConfig(false));
        const json &effective = minimum.m_config.getJson()->at("grid");
        assert(effective.at("nWfilMed") == 1 && effective.at("nWfilAvr") == 1);
    }

    void testPointFilterLargeCountsAndExpiry()
    {
        const UUID128 leafID = idForPath({7, 7});
        const GEOMETRY_POINT point = {{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0};
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"nWfilMed", 3}, {"nWfilAvr", 2},
                         {"dTexpireCell", kNsPerSec}, {"vSelectedCells", {idHex(leafID)}}});
        fixture.publish({point});
        auto *payload = fixture.m_backend.getCell(leafID)->getT();
        payload->m_nP = INT32_MAX;
        for (int i = 0; i < 4; ++i)
        {
            fixture.tick();
        }
        assert(payload->m_nPfiltered == INT32_MAX); // The average sum exceeds int32.

        // A structural parent without a payload must not hide descendant filters.
        auto *root = fixture.m_backend.getCell(UUID128(0));
        delete root->m_pT;
        root->m_pT = nullptr;
        payload->clear();
        assert(payload->m_nPfiltered == 0 && payload->m_filMed.get() == 0 &&
               payload->m_filAvr.get() == 0);
        payload->m_nP = 1;
        payload->m_tStamp = getTns();
        fixture.tick();
        assert(payload->m_nPfiltered == 1 && fixture.m_backend.bSelectedOccupied(0));

        fixture.m_backend.ageCells(getTns() - 2 * kNsPerSec);
        fixture.tick();
        assert(!fixture.m_backend.getCell(leafID) && !fixture.m_backend.bSelectedOccupied(0));
        fixture.publish({point});
        assert(fixture.m_backend.getCell(leafID)->getT()->m_nPfiltered == 1);
    }

    void testCellIDLayoutAndGeometry()
    {
        // UGLID's L27 example with OpenKAI's two reserved bits left zero.
        UUID128 example(0);
        for (char digit : string("700044000040404004040044325"))
        {
            assert(octgridChildID(example, digit - '0', example));
        }
        assert(sameID(example, UUID128(0x091aa0000000001b, 0x3802400082080410)));

        assert(sameID(idForPath({5}), UUID128(1, 0x2800000000000000)));
        assert(idHex(idForPath({5})) == "01000000000000000000000000000028");
        vector<unsigned> crossingPath(21, 0); // The 21st child occupies bits 65:63.
        crossingPath.back() = 3;
        const UUID128 crossingID(0x8000000000000015, 1);
        assert(sameID(idForPath(crossingPath), crossingID));
        assert(octgridCellChild(crossingID, 20) == 3);
        assert(sameID(idForPath(vector<unsigned>(40, 7)),
                      UUID128(0xffffffffffffffe8, 0x3fffffffffffffff)));
        vector<unsigned> lastPath(40, 0);
        lastPath.back() = 5;
        assert(sameID(idForPath(lastPath), UUID128(0x168)));

        const SELECTABLE_OCTGRID_HEADER header = {{1, -2, 3}, {8, 16, 32}, 40, 0};
        vector<unsigned> path;
        std::array<uint64_t, 3> coordinates = {};
        for (unsigned depth = 0; depth <= 40; ++depth)
        {
            const UUID128 id = idForPath(path);
            SELECTABLE_OCTGRID_CELL record;
            record.setID(id);
            assert((record.m_id[0] & 63) == depth && sameID(record.id(), id));
            std::array<float, 3> center;
            std::array<float, 3> size;
            assert(octgridCellBox(header, id, center, size));
            for (unsigned axis = 0; axis < 3; ++axis)
            {
                const double subdivisions = std::ldexp(1., depth);
                const float expectedSize = header.m_vRootCellSize[axis] / subdivisions;
                const float expectedCenter =
                    header.m_vPorigin[axis] +
                    header.m_vRootCellSize[axis] * ((coordinates[axis] + .5) / subdivisions - .5);
                assert(size[axis] == expectedSize && center[axis] == expectedCenter);
            }
            if (depth < 40)
            {
                const unsigned child = (depth * 5 + 3) % 8;
                path.push_back(child);
                for (unsigned axis = 0; axis < 3; ++axis)
                {
                    coordinates[axis] =
                        coordinates[axis] * 2 + static_cast<bool>(child & (4 >> axis));
                }
            }
        }
    }

    void testDeepGeneratedIDsAndSelection()
    {
        const UUID128 selectedID(0xffffffffffffffe8, 0x3fffffffffffffff);
        const string selectedHex = "e8ffffffffffffffffffffffffffff3f";
        Fixture fixture({{"vRootCellSize", {2, 2, 2}}, {"nMaxLevel", 40}, {"nPminBuild", 0},
                         {"vSelectedCells", {selectedHex}}});
        assert(fixture.m_backend.getSelectedCells().size() == 1);
        assert(sameID(fixture.m_backend.getSelectedCells().front(), selectedID));
        assert(!fixture.m_backend.bSelectedOccupied(0));
        // The positive root corner chooses child 7 at every depth, including where
        // float cell centers round to the input point near the deepest levels.
        const Vector3f position(1, 1, 1);
        fixture.publish({{position, {.2f, .4f, .6f}, 0}});
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 41);
        for (unsigned depth = 0; depth <= 40; ++depth)
        {
            const UUID128 id = idForPath(vector<unsigned>(depth, 7));
            const auto *cell = fixture.m_backend.getCell(position, depth);
            assert(cell && sameID(cell->m_id, id));
            assert(fixture.m_backend.getCell(id) == cell);
            assert(sameID(snapshot.m_vCell[depth].id(), id));
        }
        assert(fixture.m_backend.bSelectedOccupied(0));
        assert(!fixture.m_backend.bSelectedOccupied(1));
        assert(fixture.m_grid.saveConfig(false));
        assert((*fixture.m_config.getJson())["grid"]["vSelectedCells"] ==
               json::array({selectedHex}));
        assert(fixture.m_backend.loadConfig());
        assert(sameID(fixture.m_backend.getSelectedCells().front(), selectedID));
    }

    void testInvalidCellIDs()
    {
        Fixture fixture({{"vRootCellSize", {2, 2, 2}}, {"nMaxLevel", 40}, {"nPminBuild", 0},
                         {"vSelectedCells", {"01000000000000000000000000000038"}}});
        fixture.publish({{{1, 1, 1}, {1, 1, 1}, 0}});
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 41);
        const vector<UUID128> invalid = {
            {41, 0}, {63, 0}, // Unsupported depths.
            {0, static_cast<uint64_t>(1) << 62},
            {0, static_cast<uint64_t>(1) << 63}, // Reserved bits.
            {1 << 6, 0}, {0, static_cast<uint64_t>(1) << 59}, // Root with nonzero path bits.
            {1, 0x3900000000000000}, // A valid first child followed by unused path bits.
            {20, 1},
            {(static_cast<uint64_t>(1) << 63) | 20,
             0}, // Unused bits on either side of the word boundary.
            {(static_cast<uint64_t>(1) << 62) | 21, 0},
            {(1 << 6) | 39, 0}, // Final path segment must be zero before depth 40.
            {0, 0x01e0000000000000}, // Former encoding of child 7 with depth before the path.
        };
        for (const auto &id : invalid)
        {
            std::array<float, 3> center;
            std::array<float, 3> size;
            assert(!octgridCellBox(snapshot.m_header, id, center, size));
            assert(!fixture.m_backend.getCell(id));
            const UUID128 selected = fixture.m_backend.getSelectedCells().front();
            fixture.m_grid.jsonCmd({{"cmd", "setCellSelection"},
                                    {"vPorigin", {"0", "0", "0"}},
                                    {"vRootCellSize", {"2", "2", "2"}},
                                    {"nMaxLevel", 40},
                                    {"cellIDs", {idHex(id)}}},
                                   nullptr);
            assert(fixture.m_backend.getSelectedCells().size() == 1 &&
                   sameID(fixture.m_backend.getSelectedCells().front(), selected));
            (*fixture.m_config.getJson())["grid"]["vSelectedCells"] = json::array({idHex(id)});
            assert(!fixture.m_backend.loadConfig());
            (*fixture.m_config.getJson())["grid"]["vSelectedCells"] =
                json::array({idHex(selected)});
            assert(fixture.m_backend.loadConfig());
            fixture.publish({{{1, 1, 1}, {1, 1, 1}, 0}});
        }
        auto limitedHeader = snapshot.m_header;
        limitedHeader.m_nMaxLevel = 20;
        std::array<float, 3> center;
        std::array<float, 3> size;
        assert(!octgridCellBox(limitedHeader, idForPath(vector<unsigned>(21, 0)), center, size));
        limitedHeader.m_nMaxLevel = 41;
        assert(!octgridCellBox(limitedHeader, UUID128(0), center, size));
    }

    void testStaleAndInvalidPoints()
    {
        Fixture fixture({{"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"dTexpireCell", 300000000}, {"dTexpirePCL", 500000000}});
        const auto now = getTns();
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        fixture.m_input.set({{{0, 0, 1}, {1, 0, 0}, now - kNsPerSec},
                             {{0, 0, 1}, {1, 0, 0}, 0},
                             {{nan, 0, 1}, {1, 0, 0}, now},
                             {{0, inf, 1}, {1, 0, 0}, now},
                             {{0, 0, -inf}, {1, 0, 0}, now},
                             {{6, 0, 1}, {1, 0, 0}, now}}, now);
        fixture.tick();
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 0);
        fixture.publish({{{0, 0, 1}, {.25f, .5f, .75f}, 0}});
        assert(fixture.m_grid.get(&snapshot) == 3);
        fixture.m_backend.ageCells(getTns() - kNsPerSec);
        fixture.tick();
        assert(fixture.m_grid.get(&snapshot) == 0);
        // Expiry remains active with no new input.
        assert(!fixture.m_backend.getCell(UUID128(0))->getT());
    }

    void testPayloadClearPreservesCellIdentity()
    {
        const UUID128 leafID = idForPath({7, 7});
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"vSelectedCells", {idHex(leafID)}}});
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0}});
        auto *cell = fixture.m_backend.getCell(leafID);
        assert(cell && fixture.m_backend.bSelectedOccupied(0));
        cell->getT()->clear();
        assert(sameID(cell->m_id, leafID) && fixture.m_backend.getCell(leafID) == cell);
        assert(!fixture.m_backend.bSelectedOccupied(-1));
        cell->getT()->m_tStamp = getTns();
        assert(!fixture.m_backend.bSelectedOccupied(-1)); // A timestamp alone is not occupancy.
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {0, 1, 0}, 0}});
        assert(fixture.m_backend.getCell(leafID) == cell && cell->getT()->m_nP == 1);
        assert(fixture.m_backend.bSelectedOccupied(0));
    }

    void testGridConfigLoadAndPersistence()
    {
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"vSelectedCells", {idHex(idForPath({7, 7}))}}}, true);
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0}});
        SELECTABLE_OCTGRID_CELLS before;
        SELECTABLE_OCTGRID_CELLS after;
        assert(fixture.m_grid.get(&before) == 3);
        const json storedBefore = storedConfig(fixture);
        const json boundBefore = *fixture.m_config.getJson();
        json settings = gridConfig(fixture.m_grid);
        assert(settings.at("dTexpireCell") == "0" && settings.at("nMaxLevel") == "2");
        assert(settings.at("nWfilMed") == "1" && settings.at("nWfilAvr") == "1");
        assert(fixture.m_grid.get(&after) == 3 &&
               before.m_header.m_tStamp == after.m_header.m_tStamp);
        assert(
            fixture.m_backend.getCell(UUID128(0))->getT()->m_nP == 1 &&
               fixture.m_backend.bSelectedOccupied(0));
        assert(storedConfig(fixture) == storedBefore); // Load never writes or rebuilds occupancy.
        assert(*fixture.m_config.getJson() == boundBefore);

        settings["vPorigin"] = {"0.125", "-0.5", "1.25"};
        settings["vRootCellSize"] = {"8", "10", "12"};
        settings["dTexpireCell"] = "18446744073709551615";
        settings["dTexpirePCL"] = "9007199254740993";
        settings["nMaxCells"] = "2147483647";
        settings["nMaxLevel"] = "4";
        settings["nPminBuild"] = "2147483647";
        settings["nWfilMed"] = "2147483647";
        settings["nWfilAvr"] = "2147483647";
        const json reply = setGridConfig(fixture.m_grid, settings);
        assert(reply.at("bSuccess") == true && !reply.contains("bApplied"));
        const json current = gridConfig(fixture.m_grid);
        assert(current.at("dTexpireCell") == settings.at("dTexpireCell"));
        assert(current.at("dTexpirePCL") == settings.at("dTexpirePCL"));
        assert(current.at("nMaxCells") == settings.at("nMaxCells"));
        assert(current.at("nPminBuild") == settings.at("nPminBuild"));
        assert(current.at("nWfilMed") == settings.at("nWfilMed"));
        assert(current.at("nWfilAvr") == settings.at("nWfilAvr"));
        assert(fixture.m_grid.get(&after) == 0 && after.m_header.m_nMaxLevel == 4);
        assert(after.m_header.m_vPorigin == (std::array<float, 3>{.125f, -.5f, 1.25f}));
        assert(after.m_header.m_vRootCellSize == (std::array<float, 3>{8, 10, 12}));
        assert(storedConfig(fixture) == storedBefore && *fixture.m_config.getJson() == boundBefore);
        // Save ignores incoming drafts and persists only the current applied state.
        const json saveReply = gridCommand(fixture.m_grid,
            {{"cmd", "saveConfig"}, {"nMaxLevel", "30"}, {"nWfilMed", "1"}, {"nWfilAvr", "1"},
                {"vPorigin", {"100", "100", "100"}}, {"cellIDs", json::array()}});
        assert(saveReply.at("bSuccess") == true && saveReply.size() == 4);
        assert(gridConfig(fixture.m_grid) == current);
        const json saved = storedConfig(fixture);
        assert(saved.at("dTexpireCell").is_number_unsigned() &&
               saved.at("dTexpireCell").get<uint64_t>() == UINT64_MAX);
        assert(saved.at("dTexpirePCL").get<uint64_t>() == 9007199254740993ULL);
        assert(saved.at("nMaxCells") == INT32_MAX && saved.at("nPminBuild") == INT32_MAX);
        assert(saved.at("nWfilMed") == INT32_MAX && saved.at("nWfilAvr") == INT32_MAX);
        assert(saved.at("nMaxLevel") == 4 && saved.at("vPorigin") == json({.125f, -.5f, 1.25f}));
        Fixture restored(saved); // High cell cap must not allocate billions of cells at startup.
        assert(gridConfig(restored.m_grid) == current);
        assert(
            restored.m_backend.getSelectedCells().size() ==
               fixture.m_backend.getSelectedCells().size());
    }

    void testInvalidGridConfigIsAtomic()
    {
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"vSelectedCells", {idHex(idForPath({7, 7}))}}}, true);
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0}});
        const json original = gridConfig(fixture.m_grid);
        const json saved = storedConfig(fixture);
        const json bound = *fixture.m_config.getJson();
        SELECTABLE_OCTGRID_CELLS before;
        SELECTABLE_OCTGRID_CELLS after;
        assert(fixture.m_grid.get(&before) == 3);
        vector<json> invalid;
        for (const char *key : {"vPorigin", "vRootCellSize", "dTexpireCell", "dTexpirePCL",
                                "nMaxCells", "nMaxLevel", "nPminBuild", "nWfilMed", "nWfilAvr"})
        {
            json candidate = original;
            candidate.erase(key);
            invalid.push_back(candidate);
        }
        const vector<std::pair<string, json>> invalidValues = {
            {"vPorigin", {"1", "nan", "2"}}, {"vPorigin", {"0", "0", "1e9999"}},
            {"vPorigin", {"0", "0"}}, {"vPorigin", {0, 0, 0}},
            {"vRootCellSize", {"4", "0", "4"}}, {"vRootCellSize", {"4", "-1", "4"}},
            {"dTexpireCell", "18446744073709551616"}, {"dTexpirePCL", "-1"}, {"dTexpirePCL", "1e9"},
            {"nMaxCells", "2147483648"}, {"nMaxCells", "-1"}, {"nMaxCells", 20},
            {"nPminBuild", "2147483648"}, {"nPminBuild", "-1"}, {"nPminBuild", "1.5"},
            {"nMaxLevel", "41"}, {"nMaxLevel", "-1"}, {"nMaxLevel", "+1"}, {"nMaxLevel", " 1"},
            {"nMaxLevel", "1junk"}, {"nMaxLevel", ""}, {"nMaxLevel", false}, {"nMaxLevel", nullptr},
        };
        for (const auto &entry : invalidValues)
        {
            json candidate = original;
            candidate["vPorigin"] = {
                "1", "2", "3"}; // An early valid field must not apply before a later error.
            candidate[entry.first] = entry.second;
            invalid.push_back(candidate);
        }
        invalid.push_back({{"vPorigin", {"1", "2", "3"}}, {"vRootCellSize", {"8", "8", "8"}}});
        json oldConfig = original;
        oldConfig.erase("nWfilMed");
        oldConfig.erase("nWfilAvr");
        invalid.push_back(oldConfig);
        for (const char *key : {"nWfilMed", "nWfilAvr"})
        {
            for (const json &value :
                 json::array({"0", "-1", "2147483648", "1.5", "1e2", "", 1, false, nullptr}))
            {
                json candidate = original;
                // Invalid average must not apply the valid median window.
                candidate["nWfilMed"] = "5";
                candidate[key] = value;
                invalid.push_back(candidate);
            }
        }
        for (const auto &candidate : invalid)
        {
            const json reply = setGridConfig(fixture.m_grid, candidate);
            assert(reply.at("bSuccess") == false && reply.contains("error") &&
                   !reply.contains("bApplied"));
            assert(gridConfig(fixture.m_grid) == original && storedConfig(fixture) == saved);
            assert(*fixture.m_config.getJson() == bound);
            assert(
                fixture.m_grid.get(&after) == 3 &&
                   after.m_header.m_tStamp == before.m_header.m_tStamp);
            assert(fixture.m_backend.getCell(UUID128(0))->getT()->m_nP == 1 &&
                   fixture.m_backend.bSelectedOccupied(0));
        }
    }

    void testGridConfigUpdatesLiveFilters()
    {
        const GEOMETRY_POINT point = {{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0};
        const UUID128 leafID = idForPath({7, 7});
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 5},
                         {"vSelectedCells", {idHex(leafID)}}}, true);
        fixture.publish({point, point});
        auto *leaf = fixture.m_backend.getCell(leafID);
        const auto stamp = leaf->getT()->m_tStamp;
        const json bound = *fixture.m_config.getJson();
        const json saved = storedConfig(fixture);
        json settings = gridConfig(fixture.m_grid);
        settings["nWfilMed"] = "3";
        settings["nWfilAvr"] = "3";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(fixture.m_backend.getCell(leafID) == leaf && leaf->getT()->m_tStamp == stamp);
        assert(leaf->getT()->m_nP == 2 && leaf->getT()->m_nPfiltered == 2);
        assert(sameID(fixture.m_backend.getSelectedCells().front(), leafID));
        fixture.publish(vector<GEOMETRY_POINT>(6, point)); // 2 -> 8 yields average 5.
        for (int level = 0; level <= 2; ++level)
        {
            assert(fixture.m_backend.getCell(point.m_vP, level)->getT()->m_nPfiltered == 5);
        }
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 0 && !fixture.m_backend.bSelectedOccupied(5));
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(gridConfig(fixture.m_grid) == settings &&
               leaf->getT()->m_nPfiltered == 5); // Unchanged Apply/Load do not sample.

        settings["nWfilAvr"] = "1"; // Reset existing histories and seed from raw count 8.
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(fixture.m_grid.get(&snapshot) == 3 && fixture.m_backend.bSelectedOccupied(5));
        assert(leaf->getT()->m_nP == 8 && leaf->getT()->m_nPfiltered == 8);
        fixture.publish(vector<GEOMETRY_POINT>(6, point)); // Median warmup passes 14 through.
        fixture.publish(vector<GEOMETRY_POINT>(6, point)); // Full median [8,14,20] produces 14.
        assert(leaf->getT()->m_nP == 20 && leaf->getT()->m_nPfiltered == 14);
        settings["nWfilMed"] = "1";
        settings["nWfilAvr"] = "3";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(leaf->getT()->m_nPfiltered == 20);
        fixture.publish(vector<GEOMETRY_POINT>(6, point));
        assert(leaf->getT()->m_nPfiltered == 23);
        settings["nWfilAvr"] = "1";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(leaf->getT()->m_nPfiltered == 26 && fixture.m_backend.getCell(leafID) == leaf);
        assert(*fixture.m_config.getJson() == bound && storedConfig(fixture) == saved);

        // Newly allocated cells inherit applied windows, not the launch JSON values.
        settings["nWfilAvr"] = "3";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        GEOMETRY_POINT other = point;
        other.m_vP = {-1.5f, -1.5f, -1.5f};
        fixture.publish({other, other});
        fixture.publish(vector<GEOMETRY_POINT>(6, other));
        assert(fixture.m_backend.getCell(other.m_vP)->getT()->m_nPfiltered == 5);
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);
        Fixture restored(storedConfig(fixture));
        assert(gridConfig(restored.m_grid) == settings);
    }

    void testGridConfigRebuildsAndRemapsSelection()
    {
        const UUID128 leaf = idForPath({7, 7});
        const UUID128 parent = idForPath({7});
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"vSelectedCells", {idHex(leaf)}}}, true);
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0}});
        json settings = gridConfig(fixture.m_grid);
        settings["nMaxLevel"] = "1";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 0 && snapshot.m_header.m_nMaxLevel == 1);
        assert(!fixture.m_backend.getCell(UUID128(0))->getT() &&
               !fixture.m_backend.bSelectedOccupied(0));
        assert(fixture.m_backend.getSelectedCells().size() == 1 &&
               sameID(fixture.m_backend.getSelectedCells().front(), parent));
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({idHex(leaf)}));
        assert((*fixture.m_config.getJson())["grid"]["nMaxLevel"] == 2);
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({idHex(parent)}));
        Fixture restored(storedConfig(fixture));
        assert(sameID(restored.m_backend.getSelectedCells().front(), parent));
        fixture.tick(); // A geometry edit replays the current frame exactly once.
        assert(fixture.m_grid.get(&snapshot) == 2 &&
               fixture.m_backend.getCell(UUID128(0))->getT()->m_nP == 1 &&
               fixture.m_backend.bSelectedOccupied(0));
        fixture.tick();
        assert(fixture.m_backend.getCell(UUID128(0))->getT()->m_nP == 1);

        w_GridReplyTransport transport;
        fixture.m_grid.jsonCmd({{"cmd", "setCellSelection"},
                                {"vPorigin", {"0", "0", "0"}},
                                {"vRootCellSize", {"4", "4", "4"}},
                                {"nMaxLevel", 2},
                                {"cellIDs", {idHex(leaf)}}},
                               &transport);
        assert(transport.m_replies.back().at("bSuccess") == false);
        assert(sameID(fixture.m_backend.getSelectedCells().front(),
                      parent)); // Stale depth cannot enter persisted selection.

        settings["nMaxLevel"] = "3";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(fixture.m_grid.get(&snapshot) == 0 && snapshot.m_header.m_nMaxLevel == 3);
        fixture.tick();
        assert(
            fixture.m_grid.get(&snapshot) == 4 &&
               sameID(fixture.m_backend.getSelectedCells().front(), parent));
        settings["vPorigin"] = {"1", "1", "1"};
        settings["vRootCellSize"] = {"2", "2", "2"};
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        assert(fixture.m_backend.getSelectedCells().size() == 1 &&
               sameID(fixture.m_backend.getSelectedCells().front(), UUID128(0)));
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({idHex(parent)}));
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({idHex(UUID128(0))}));
        fixture.m_grid.jsonCmd({{"cmd", "setCellSelection"},
                                {"vPorigin", {"0", "0", "0"}},
                                {"vRootCellSize", {"4", "4", "4"}},
                                {"nMaxLevel", 3},
                                {"cellIDs", json::array()}},
                               &transport);
        assert(transport.m_replies.back().at("bSuccess") == false);
        assert(fixture.m_backend.getSelectedCells().size() == 1 &&
               sameID(fixture.m_backend.getSelectedCells().front(), UUID128(0)));
        settings["nMaxLevel"] = "0";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true);
        fixture.tick();
        assert(fixture.m_grid.get(&snapshot) == 1 && snapshot.m_header.m_nMaxLevel == 0);
    }

    void testGridConfigRuntimeLimitsAndSaveFailure()
    {
        Fixture fixture({{"nMaxLevel", 2}, {"nPminBuild", 0}}, true);
        const GEOMETRY_POINT point = {{1, 1, 1}, {1, 0, 0}, 0};
        fixture.publish({point, point, point});
        json settings = gridConfig(fixture.m_grid);
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 3);
        settings["nMaxCells"] = "1";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true &&
               fixture.m_grid.get(&snapshot) == 1);
        settings["nPminBuild"] = "3";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true &&
               fixture.m_grid.get(&snapshot) == 0);
        settings["nPminBuild"] = "2";
        settings["nMaxCells"] = "0";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true &&
               fixture.m_grid.get(&snapshot) == 0);
        settings["nMaxCells"] = "10";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true &&
               fixture.m_grid.get(&snapshot) == 3);
        assert(fixture.m_backend.getCell(UUID128(0))->getT()->m_nP ==
               3); // Publication updates never recount points.
        fixture.m_backend.ageCells(getTns() - kNsPerSec);
        settings["dTexpireCell"] = "1";
        assert(setGridConfig(fixture.m_grid, settings).at("bSuccess") == true &&
               fixture.m_grid.get(&snapshot) == 0);

        Fixture noFile({{"nMaxLevel", 2}});
        const json bound = *noFile.m_config.getJson();
        settings = gridConfig(noFile.m_grid);
        settings["nMaxLevel"] = "3";
        const json reply = setGridConfig(noFile.m_grid, settings);
        assert(reply.at("bSuccess") == true && !reply.contains("bApplied"));
        assert(*noFile.m_config.getJson() == bound);
        const json saveReply = gridCommand(noFile.m_grid, {{"cmd", "saveConfig"}});
        assert(saveReply.at("bSuccess") == false && saveReply.contains("error") &&
               !saveReply.contains("bApplied"));
        assert(gridConfig(noFile.m_grid).at("nMaxLevel") == "3");
        assert(noFile.m_grid.get(&snapshot) == 0 && snapshot.m_header.m_nMaxLevel == 3);
    }

    void testCellSelectionApplyLoadAndSave()
    {
        const string initialID = idHex(idForPath({7}));
        const string appliedID = idHex(idForPath({7, 7}));
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}, {"nPminBuild", 0},
                         {"vSelectedCells", {initialID}}}, true);
        fixture.publish({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, 0}});
        const json diskBefore = storedConfig(fixture);
        const json boundBefore = *fixture.m_config.getJson();
        SELECTABLE_OCTGRID_CELLS before;
        SELECTABLE_OCTGRID_CELLS after;
        assert(fixture.m_grid.get(&before) == 3);
        const json snapshotReply = gridCommand(fixture.m_grid, {{"cmd", "getCellSelection"}});
        const uint64_t selectionStamp = std::stoull(snapshotReply.at("tStamp").get<string>());
        assert(selectionStamp >= before.m_header.m_tStamp);
        json selection = cellSelection(fixture.m_grid);
        assert(selection.at("vPorigin") == json({"0.0", "0.0", "0.0"}));
        assert(selection.at("vRootCellSize") == json({"4.0", "4.0", "4.0"}));
        assert(selection.at("nMaxLevel").is_number_integer() && selection.at("nMaxLevel") == 2);
        assert(selection.at("cellIDs") == json::array({initialID}));
        selection["cellIDs"] = {appliedID};
        const json appliedReply = setCellSelection(fixture.m_grid, selection);
        assert(appliedReply.at("bSuccess") == true);
        assert(std::stoull(appliedReply.at("tStamp").get<string>()) >= selectionStamp);
        assert(cellSelection(fixture.m_grid) == selection &&
               fixture.m_backend.bSelectedOccupied(0));
        assert(storedConfig(fixture) == diskBefore && *fixture.m_config.getJson() == boundBefore);
        assert(fixture.m_grid.get(&after) == 3 &&
               after.m_header.m_tStamp == before.m_header.m_tStamp);

        const vector<std::pair<string, json>> invalidValues = {
            {"nMaxLevel", 1}, {"nMaxLevel", 3}, {"nMaxLevel", "2"}, {"nMaxLevel", 2.0},
            {"nMaxLevel", UINT64_MAX}, {"nMaxLevel", nullptr},
            {"vPorigin", {"1", "0", "0"}}, {"vRootCellSize", {"8", "4", "4"}},
            {"cellIDs", nullptr}, {"cellIDs", {appliedID, "invalid"}},
            {"cellIDs", {appliedID, idHex(idForPath({7, 7, 7}))}},
        };
        for (const auto &entry : invalidValues)
        {
            json candidate = selection;
            candidate[entry.first] = entry.second;
            const json reply = setCellSelection(fixture.m_grid, candidate);
            assert(reply.at("bSuccess") == false && reply.contains("error"));
            assert(cellSelection(fixture.m_grid) == selection);
        }
        json missingDepth = selection;
        missingDepth.erase("nMaxLevel");
        assert(setCellSelection(fixture.m_grid, missingDepth).at("bSuccess") == false);
        for (const char *oldCommand : {"octGridCellSelect", "loadCellSelect", "cellSelect"})
        {
            json oldRequest = selection;
            oldRequest["cmd"] = oldCommand;
            oldRequest["cellIDs"] = json::array();
            const json reply = gridCommand(fixture.m_grid, oldRequest);
            assert(reply.at("bSuccess") == false && reply.contains("error"));
            assert(cellSelection(fixture.m_grid) == selection);
        }
        assert(storedConfig(fixture) == diskBefore && *fixture.m_config.getJson() == boundBefore);
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({appliedID}));
        Fixture restored(storedConfig(fixture));
        assert(cellSelection(restored.m_grid) == selection);

        const json savedBound = *fixture.m_config.getJson();
        selection["cellIDs"] = json::array();
        assert(setCellSelection(fixture.m_grid, selection).at("bSuccess") == true);
        assert(fixture.m_backend.getSelectedCells().empty() &&
               !fixture.m_backend.bSelectedOccupied(0));
        assert(cellSelection(fixture.m_grid).at("cellIDs").empty());
        assert(storedConfig(fixture).at("vSelectedCells") == json::array({appliedID}) &&
               *fixture.m_config.getJson() == savedBound);
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);
        assert(storedConfig(fixture).at("vSelectedCells").empty());

        w_GridReplyTransport transport;
        fixture.m_grid.jsonCmd({{"cmd", "getCellSelection"}}, &transport);
        assert(!transport.m_replies.back().contains("requestId") &&
               transport.m_replies.back().at("bSuccess") == true);
        fixture.m_grid.jsonCmd({{"cmd", "getGridConfig"}, {"requestId", 987654321}}, &transport);
        assert(transport.m_replies.back().at("requestId") == 987654321);
    }

    void testRuntimeWithoutEditor()
    {
        Fixture fixture({{"vRootCellSize", {4, 4, 4}}, {"nMaxLevel", 2}}, true);
        json selection = cellSelection(fixture.m_grid);
        const UUID128 selected = idForPath({7, 7});
        selection["cellIDs"] = {idHex(selected)};
        assert(setCellSelection(fixture.m_grid, selection).at("bSuccess") == true);
        assert(gridCommand(fixture.m_grid, {{"cmd", "saveConfig"}}).at("bSuccess") == true);

        // Restart the saved launch file with all editor/viewer instances disabled.
        JsonCfg launch;
        assert(launch.readFromFile(fixture.m_configPath));
        json &config = *launch.getJson();
        config["editor"]["bON"] = false;
        config["viewer"] = {{"class", "w_WebSelectableOctGrid"}, {"bON", false}};
        config["commands"] = {{"class", "w_JSONCmd"}, {"bON", false}};
        config["points"] = {{"type", "dataObject"}, {"class", "d_PCLFrame"}};
        config["grid"]["bON"] = true;
        config["grid"]["d_PCLFrameVectorIn"] = {"points"};
        config["grid"]["thread"]["fps"] = 100;
        assert(launch.saveToFile());

        InstanceMgr instances;
        assert(instances.loadJsonFiles(fixture.m_configPath) && instances.createAll());
        assert(!instances.findModule("editor") && !instances.findModule("viewer") &&
               !instances.findModule("commands"));
        assert(instances.initAll() && instances.linkAll());
        auto *backend = static_cast<w_OctreeGridPCL *>(instances.findModule("grid"));
        auto *pPointsout = static_cast<d_PCLFrame *>(instances.findDataObject("points"));
        assert(backend && pPointsout && backend->getSelectedCells().size() == 1);
        assert(sameID(backend->getSelectedCells().front(), selected));
        assert(!backend->bSelectedOccupied(0));
        // Returned selections are snapshots, not mutable aliases into the runtime grid.
        auto copy = backend->getSelectedCells();
        copy.clear();
        assert(backend->getSelectedCells().size() == 1);
        const auto stamp = getTns();
        pPointsout->set({{{1.5f, 1.5f, 1.5f}, {1, 0, 0}, stamp}}, stamp);
        assert(instances.startAll());
        const auto deadline = getTns() + 2 * kNsPerSec;
        while (!backend->bSelectedOccupied(0) && getTns() < deadline)
        {
            usleep(1000);
        }
        assert(backend->bSelectedOccupied(0) && !backend->bSelectedOccupied(1));
        assert(backend->saveConfig(true));
        assert(launch.readFromFile(fixture.m_configPath));
        assert(launch.getJson()->at("grid").at("vSelectedCells") == json::array({idHex(selected)}));
        assert(!launch.getJson()->at("editor").contains("vSelectedCells"));
        instances.stopAll();
        instances.cleanAll();
    }

    void testStoppingEditorLeavesBackendRunning()
    {
        Fixture fixture(
            {{"nMaxLevel", 1}, {"nPminBuild", 0}, {"vSelectedCells", {idHex(UUID128(0))}}});
        auto publish = [&fixture]()
        {
            const auto stamp = getTns();
            fixture.m_input.set({{{1, 1, 1}, {1, 0, 0}, stamp}}, stamp);
        };
        assert(fixture.m_backend.start() && fixture.m_grid.start());
        publish();
        SELECTABLE_OCTGRID_CELLS snapshot;
        auto deadline = getTns() + 2 * kNsPerSec;
        while (fixture.m_grid.get(&snapshot) == 0 && getTns() < deadline)
        {
            usleep(1000);
        }
        assert(fixture.m_grid.get(&snapshot) == 2 && fixture.m_backend.bSelectedOccupied(0));
        fixture.m_grid.stop(); // Join the editor worker before its linked backend can be released.
        fixture.m_grid.get(&snapshot);
        const auto lastDraw = snapshot.m_header.m_tStamp;
        publish();
        deadline = getTns() + 2 * kNsPerSec;
        while (!fixture.m_backend.bSelectedOccupied(1) && getTns() < deadline)
        {
            usleep(1000);
        }
        assert(fixture.m_backend.bSelectedOccupied(1));
        fixture.m_grid.get(&snapshot);
        assert(snapshot.m_header.m_tStamp == lastDraw);
    }

    void testEditorLinkValidation()
    {
        JsonCfg config;
        config.setJson(
            {{"editor", {{"class", "w_SelectableOctGridPCL"}, {"w_OctreeGridPCL", "missing"}}}});
        w_SelectableOctGridPCL editor;
        editor.setName("editor");
        editor.setConfig(&config, &(*config.getJson())["editor"]);
        InstanceMgr instances;
        assert(editor.loadConfig() && !editor.link(&instances) && !editor.start());
        w_GridReplyTransport transport;
        editor.jsonCmd({{"cmd", "getCellSelection"}}, &transport);
        assert(
            transport.m_replies.size() == 1 && transport.m_replies.back().at("bSuccess") == false);
    }

    void testDenseSampleCloud()
    {
        // Reproduce the sample's original 300 ms cell expiry. Its unoptimized
        // per-point Eigen arithmetic took over a second and erased the entire
        // freshly constructed grid before publishing any occupied cells.
        Fixture fixture({{"vRootCellSize", {5, 5, 5}}, {"nMaxLevel", 5},
                         {"nMaxCells", 18333}, {"nPminBuild", 100},
                         {"dTexpireCell", 300000000}, {"dTexpirePCL", 500000000}});
        vector<GEOMETRY_POINT> points;
        points.reserve(640 * 480);
        for (int y = 0; y < 480; ++y)
        {
            for (int x = 0; x < 640; ++x)
            {
                points.push_back({{(x - 320) * .003f, (y - 240) * .003f, 1}, {.25f, .5f, .75f}, 0});
            }
        }
        const auto start = getTns();
        fixture.publish(std::move(points));
        const double elapsedMs = static_cast<double>(getTns() - start) / kNsPerMs;
        SELECTABLE_OCTGRID_CELLS snapshot;
        assert(fixture.m_grid.get(&snapshot) == 213);
        const auto *root = fixture.m_backend.getCell(UUID128(0));
        assert(root && root->getT()->m_nP == 640 * 480);
        assert((root->getT()->m_vC - Vector4f(.25f, .5f, .75f, 1)).norm() < 1e-6f);
        assert(snapshot.m_header.m_nMaxLevel == 5);
        assert(snapshot.m_header.m_vRootCellSize == (std::array<float, 3>{5, 5, 5}));
        std::cout << "Dense sample cloud: " << snapshot.m_vCell.size()
              << " occupied cells in " << elapsedMs << " ms\n";
    }
}

int main()
{
    testOctreeGridBase();
    testCountsColorsAndPaths();
    testSingleSampleFilters();
    testPointFilterBypass();
    testPointFilterWindowsAndOccupancy();
    testPointFilterLargeCountsAndExpiry();
    testCellIDLayoutAndGeometry();
    testDeepGeneratedIDsAndSelection();
    testInvalidCellIDs();
    testStaleAndInvalidPoints();
    testPayloadClearPreservesCellIdentity();
    testGridConfigLoadAndPersistence();
    testInvalidGridConfigIsAtomic();
    testGridConfigUpdatesLiveFilters();
    testGridConfigRebuildsAndRemapsSelection();
    testGridConfigRuntimeLimitsAndSaveFailure();
    testCellSelectionApplyLoadAndSave();
    testRuntimeWithoutEditor();
    testStoppingEditorLeavesBackendRunning();
    testEditorLinkValidation();
    testDenseSampleCloud();
    std::cout << "Octree grid regressions passed\n";
}
