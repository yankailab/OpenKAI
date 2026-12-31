#include "../../src/UI/Viewer/Web/w_WebGeometry.h"
#include "../../src/UI/Viewer/Web/w_WebSelectableOctGrid.h"
#include "../../src/Instance/InstanceMgr.h"

#include <cassert>
#include <cstring>
#include <iostream>

namespace
{
	using namespace kai;
	namespace wire = webselectableoctgrid;

	uint32_t readU32(const std::vector<uint8_t> &bytes, size_t at)
	{
		uint32_t value = 0;
		for (unsigned i = 0; i < 4; ++i)
		{
			value |= static_cast<uint32_t>(bytes.at(at + i)) << (i * 8);
		}
		return value;
	}

	float readFloat(const std::vector<uint8_t> &bytes, size_t at)
	{
		const uint32_t value = readU32(bytes, at);
		float result;
		std::memcpy(&result, &value, sizeof(result));
		return result;
	}

	template <class Viewer>
	void linkTest(JsonCfg &cfg, json &config, InstanceMgr &instances)
	{
		Viewer viewer;
		viewer.setName("viewer");
		viewer.setConfig(&cfg, &config);
		assert(viewer.loadConfig() && viewer.link(&instances));
		// A large cap still fails at link time when its worst-case frame cannot fit.
		config["nPbuf"] = 20000000;
		config["vGeometry"][1]["nP"] = 20000000;
		assert(viewer.loadConfig() && !viewer.link(&instances));
	}

	void configuredCapsTest()
	{
		JsonCfg cfg;
		assert(cfg.readFromFile("jsonCfg/WebViewer3D.json"));
		json &config = *cfg.getJson();
		InstanceMgr instances;
		for (const char *name : {"pcFilePoints", "scPC"})
		{
			assert(instances.addDataObject(name, &cfg, &config[name]));
		}
		assert(instances.addModule("octGridPCL", &cfg, &config["octGridPCL"]));
		assert(instances.addModule("octGrid", &cfg, &config["octGrid"]));
		assert(instances.initAll() && instances.linkAll());

		const json original = config["viewer"];
		SelectableOctGridSources sources;
		std::string error;
		const int nP = original.at("nPbuf");
		const int nL = original.at("nLbuf");
		assert(sources.link(original, &instances, nP, nL, 18333, error));
		assert(sources.m_vGeometry.size() == 2);
		assert(sources.m_vGeometry[0].m_name == "scPC" && sources.m_vGeometry[0].m_nP == 400000);
		assert(sources.m_vGeometry[1].m_name == "pcFilePoints" &&
		       sources.m_vGeometry[1].m_nP == 9000000);

		assert(sources.link(original, &instances, 123, nL, 18333, error));
		for (const auto &source : sources.m_vGeometry)
		{
			assert(source.m_nP == 123);
		}
		assert(sources.link(original, &instances, 0, nL, 18333, error));
		for (const auto &source : sources.m_vGeometry)
		{
			assert(source.m_nP == 0);
		}
		json disabled = original;
		disabled["vGeometry"][1]["nP"] = 0;
		assert(sources.link(disabled, &instances, nP, nL, 18333, error));
		assert(sources.m_vGeometry[0].m_nP == 400000 && sources.m_vGeometry[1].m_nP == 0);

		linkTest<w_WebSelectableOctGrid>(cfg, config["viewer"], instances);
		config["viewer"] = original;
		config["viewer"].erase("vSelectableOctGrid");
		config["viewer"].erase("nCbuf");
		config["viewer"]["class"] = "w_WebGeometry";
		linkTest<w_WebGeometry>(cfg, config["viewer"], instances);
	}

	void largeFrameTest()
	{
		// Just over the former 64 MiB wire limit, with markers beyond the old 400k cap.
		constexpr size_t kCount = 4500001;
		std::vector<float> positions(kCount * 3, 0);
		std::vector<uint8_t> colors(kCount * 3, 255);
		positions[400000 * 3] = 17;
		positions[(kCount - 1) * 3] = 101;
		positions[(kCount - 1) * 3 + 1] = -202;
		positions[(kCount - 1) * 3 + 2] = 303;
		colors[(kCount - 1) * 3] = 11;
		colors[(kCount - 1) * 3 + 1] = 22;
		colors[(kCount - 1) * 3 + 2] = 33;
		constexpr float kBounds[6] = {0, -202, 0, 101, 0, 303};
		std::vector<uint8_t> frame;
		frame.reserve(wire::kHeaderBytes + wire::kObjectBytes + wire::vertexBytes(kCount));
		wire::begin(frame, wire::Type::Points, 7, 123);
		wire::points(frame, 1, 2, kBounds, positions, colors);
		wire::finish(frame, 1);
		assert(frame.size() > 64 * 1024 * 1024 && frame.size() <= wire::kMaxFrameBytes);
		assert(readU32(frame, 16) == 1 && readU32(frame, 20) == frame.size());
		assert(readU32(frame, wire::kHeaderBytes + 4) == kCount);
		const size_t payload = wire::kHeaderBytes + wire::kObjectBytes;
		assert(readFloat(frame, payload + 400000 * 12) == 17);
		for (size_t axis = 0; axis < 3; ++axis)
		{
			const size_t component = (kCount - 1) * 3 + axis;
			assert(readFloat(frame, payload + component * 4) == positions[component]);
			assert(frame.at(payload + positions.size() * 4 + component) == colors[component]);
		}
		assert(frame.back() == 0); // RGB payload padding is retained after the final point.
	}

	GEOMETRY_POINT point(float position, uint64_t stamp)
	{
		GEOMETRY_POINT value;
		value.m_vP = Vector3f(position, 0, 0);
		value.m_tStamp = stamp;
		return value;
	}

	vector<uint8_t> snapshot(const WebGeometryCache &cache)
	{
		vector<uint8_t> frame;
		wire::begin(frame, wire::Type::Points, 1, 0);
		cache.appendTo(frame);
		wire::finish(frame, 1);
		return frame;
	}

	void retainedPointFrameTest()
	{
		d_PCLFrame points;
		assert(points.clear(4));
		VIEWER_GEOMETRY_SOURCE source;
		source.m_pPCLFramein = &points;
		source.m_nP = 4;
		WebGeometryCache cache;

		points.add({point(1, 10), point(999, 0), point(2, 20)}, 100);
		assert(cache.refresh(source, wire::Type::Points, 1, 0));
		auto frame = snapshot(cache);
		assert(readU32(frame, wire::kHeaderBytes + 4) == 2);
		assert(readFloat(frame, wire::kHeaderBytes + wire::kObjectBytes) == 1);
		assert(!cache.refresh(source, wire::Type::Points, 1, 0));
		points.add({point(3, 30), point(4, 40)}, 200);
		assert(cache.refresh(source, wire::Type::Points, 1, 0));
		frame = snapshot(cache);
		assert(readU32(frame, wire::kHeaderBytes + 4) == 3);
		const size_t payload = wire::kHeaderBytes + wire::kObjectBytes;
		// Whole-frame reads retain physical ring order after the buffer wraps.
		assert(readFloat(frame, payload) == 4 && readFloat(frame, payload + 12) == 2 &&
		       readFloat(frame, payload + 24) == 3);
		assert(cache.refresh(source, wire::Type::Points, 1, 31));
		frame = snapshot(cache);
		assert(readU32(frame, wire::kHeaderBytes + 4) == 1);
		assert(readFloat(frame, payload) == 4);
	}

	void oversizedFrameTest()
	{
		std::vector<uint8_t> frame;
		wire::begin(frame, wire::Type::Points, 0, 0);
		const auto before = frame;
		const size_t capacity = frame.capacity();
		constexpr float kBounds[6] = {};
		const size_t largestPayload =
		    wire::kMaxFrameBytes - wire::kHeaderBytes - wire::kObjectBytes;
		for (size_t payload : {largestPayload + 1, wire::kMaxFrameBytes + 1})
		{
			bool rejected = false;
			try
			{
				wire::objectHeader(frame, wire::Type::Points, 0, 1, 2, 1, kBounds, payload);
			}
			catch (const std::length_error &)
			{
				rejected = true;
			}
			assert(rejected && frame == before && frame.capacity() == capacity);
		}
	}

	void cellIDWireTest()
	{
		SELECTABLE_OCTGRID_CELLS grid;
		grid.m_header = {{1, -2, 3}, {8, 16, 32}, 40, 123456789};
		const UUID128 id(0x6af37bc048d159e8, 0x0048d159e26af362);
		SELECTABLE_OCTGRID_CELL cell;
		cell.setID(id);
		cell.m_vC[0] = 11;
		cell.m_vC[1] = 22;
		cell.m_vC[2] = 33;
		cell.m_vC[3] = 44;
		grid.m_vCell.push_back(cell);
		constexpr uint8_t kExpectedID[] = {0xe8, 0x59, 0xd1, 0x48, 0xc0, 0x7b, 0xf3, 0x6a,
		                                   0x62, 0xf3, 0x6a, 0xe2, 0x59, 0xd1, 0x48, 0x00};
		constexpr float kBounds[6] = {-3, -10, -13, 5, 6, 19};
		std::vector<uint8_t> frame;
		wire::begin(frame, wire::Type::Cells, 8, grid.m_header.m_tStamp);
		wire::cells(frame, 3, .5f, kBounds, grid);
		wire::finish(frame, 1);
		assert(readU32(frame, 0) == 0x38443357 && readU32(frame, 4) == 8);
		assert(frame.size() ==
		       wire::kHeaderBytes + wire::kObjectBytes + wire::kGridHeaderBytes + 20);
		const size_t header = wire::kHeaderBytes + wire::kObjectBytes;
		assert(readU32(frame, header + 24) == 40 && readU32(frame, header + 32) == 123456789);
		const size_t payload = header + wire::kGridHeaderBytes;
		assert(std::memcmp(frame.data() + payload, kExpectedID, sizeof(kExpectedID)) == 0);
		assert(std::memcmp(frame.data() + payload + 16, cell.m_vC, 4) == 0);
		SELECTABLE_OCTGRID_CELL decoded;
		std::memcpy(&decoded, frame.data() + payload, sizeof(decoded));
		const UUID128 decodedID = decoded.id();
		assert(decodedID.m_uint64[0] == id.m_uint64[0] && decodedID.m_uint64[1] == id.m_uint64[1]);
		std::array<float, 3> originalCenter;
		std::array<float, 3> originalSize;
		std::array<float, 3> decodedCenter;
		std::array<float, 3> decodedSize;
		assert(octgridCellBox(grid.m_header, id, originalCenter, originalSize));
		assert(octgridCellBox(grid.m_header, decodedID, decodedCenter, decodedSize));
		assert(decodedCenter == originalCenter && decodedSize == originalSize);
	}
}

int main()
{
	configuredCapsTest();
	largeFrameTest();
	retainedPointFrameTest();
	oversizedFrameTest();
	cellIDWireTest();
	std::cout
	    << "Web geometry configured caps, large point frames, frame limits and cell IDs passed\n";
}
