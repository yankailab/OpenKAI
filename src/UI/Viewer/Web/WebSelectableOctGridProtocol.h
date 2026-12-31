#ifndef OPENKAI_UI_VIEWER_WEB_WEB_SELECTABLE_OCT_GRID_PROTOCOL_H
#define OPENKAI_UI_VIEWER_WEB_WEB_SELECTABLE_OCT_GRID_PROTOCOL_H

#include <array>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>

#include "../../../Universe/Grid/w_SelectableOctGridPCL.h"

#include <cstddef>

namespace kai::webselectableoctgrid
{
	constexpr uint32_t kMagic = 0x38443357; // W3D8
	constexpr uint32_t kVersion = 8;

	enum class Type : uint32_t
	{
		Points = 1, Lines = 2, Cells = 3
	};

	constexpr std::array<Type, 3> kTypes = {Type::Points, Type::Lines, Type::Cells};

	inline const char *name(Type type)
	{
		switch (type)
		{
		case Type::Points:
			return "points";
		case Type::Lines:
			return "lines";
		case Type::Cells:
			return "cells";
		}
		throw std::invalid_argument("Invalid geometry stream type");
	}

	constexpr size_t kHeaderBytes = 32;
	constexpr size_t kObjectBytes = 40;
	constexpr size_t kGridHeaderBytes = 40;
	constexpr size_t kCellBytes = sizeof(SELECTABLE_OCTGRID_CELL);
	constexpr size_t kMaxFrameBytes = 256 * 1024 * 1024;

	inline size_t vertexBytes(size_t count)
	{
		return (count * 15 + 3) & ~static_cast<size_t>(3);
	}

	inline void u32(std::vector<uint8_t> &bytes, size_t at, uint32_t value)
	{
		for (unsigned i = 0; i < 4; ++i)
		{
			bytes.at(at + i) = static_cast<uint8_t>(value >> (8 * i));
		}
	}

	inline void f32(std::vector<uint8_t> &bytes, size_t at, float value)
	{
		static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
		              "IEEE float32 required");
		uint32_t bits;
		std::memcpy(&bits, &value, 4);
		u32(bytes, at, bits);
	}

	inline void u64(std::vector<uint8_t> &bytes, size_t at, uint64_t value)
	{
		u32(bytes, at, static_cast<uint32_t>(value));
		u32(bytes, at + 4, static_cast<uint32_t>(value >> 32));
	}

	inline void floats(std::vector<uint8_t> &bytes, const std::vector<float> &values)
	{
		if (values.empty())
		{
			return;
		}
		const size_t at = bytes.size();
		bytes.resize(at + values.size() * 4);
		constexpr uint16_t kEndianProbe = 1;
		if (*reinterpret_cast<const uint8_t *>(&kEndianProbe))
		{
			std::memcpy(bytes.data() + at, values.data(), values.size() * 4);
		}
		else
		{
			for (size_t i = 0; i < values.size(); ++i)
			{
				f32(bytes, at + i * 4, values[i]);
			}
		}
	}

	inline void begin(std::vector<uint8_t> &bytes, Type type, uint32_t sequence,
	                  uint64_t timestampNs)
	{
		name(type); // validate before writing
		bytes.assign(kHeaderBytes, 0);
		u32(bytes, 0, kMagic);
		u32(bytes, 4, kVersion);
		u32(bytes, 8, static_cast<uint32_t>(type));
		u32(bytes, 12, sequence);
		u64(bytes, 24, timestampNs);
	}

	inline void objectHeader(std::vector<uint8_t> &bytes, Type type, uint32_t id, size_t count,
	    float pointSize, float opacity, const float bounds[6], size_t payloadBytes)
	{
		if (bytes.size() < kHeaderBytes || bytes[8] != static_cast<uint32_t>(type))
		{
			throw std::invalid_argument("Geometry type does not match stream");
		}
		if (count > UINT32_MAX || payloadBytes > kMaxFrameBytes ||
		    bytes.size() + kObjectBytes + payloadBytes > kMaxFrameBytes)
		{
			throw std::length_error("Geometry stream exceeds the 256 MiB frame limit");
		}
		const size_t at = bytes.size();
		bytes.resize(at + kObjectBytes);
		u32(bytes, at, id);
		u32(bytes, at + 4, static_cast<uint32_t>(count));
		f32(bytes, at + 8, pointSize);
		f32(bytes, at + 12, opacity);
		for (size_t i = 0; i < 6; ++i)
		{
			f32(bytes, at + 16 + i * 4, bounds[i]);
		}
	}

	inline void vertices(std::vector<uint8_t> &bytes, Type type, uint32_t id, float pointSize,
	                     const float bounds[6], const std::vector<float> &positions,
	                     const std::vector<uint8_t> &colors)
	{
		const size_t components = type == Type::Points ? 3 : 6;
		if ((type != Type::Points && type != Type::Lines) || positions.size() % components ||
		    colors.size() != positions.size())
		{
			throw std::invalid_argument("Invalid geometry attribute lengths");
		}
		const size_t payloadBytes = vertexBytes(positions.size() / 3);
		objectHeader(bytes, type, id, positions.size() / components, pointSize, 1, bounds,
		             payloadBytes);
		const size_t end = bytes.size() + payloadBytes;
		floats(bytes, positions);
		bytes.insert(bytes.end(), colors.begin(), colors.end());
		bytes.resize(end, 0); // Align the next object's float32 positions after RGB8.
	}

	inline void points(std::vector<uint8_t> &bytes, uint32_t id, float pointSize,
	                   const float bounds[6],
	                   const std::vector<float> &positions, const std::vector<uint8_t> &colors)
	{
		vertices(bytes, Type::Points, id, pointSize, bounds, positions, colors);
	}

	inline void lines(std::vector<uint8_t> &bytes, uint32_t id,
	                  const float bounds[6],
	                  const std::vector<float> &positions, const std::vector<uint8_t> &colors)
	{
		vertices(bytes, Type::Lines, id, 1, bounds, positions, colors);
	}

	inline void cells(std::vector<uint8_t> &bytes, uint32_t id, float opacity,
	                  const float bounds[6],
	                  const SELECTABLE_OCTGRID_CELLS &grid)
	{
		objectHeader(bytes, Type::Cells, id, grid.m_vCell.size(), 1, opacity, bounds,
		             kGridHeaderBytes + grid.m_vCell.size() * kCellBytes);
		const size_t at = bytes.size();
		bytes.resize(at + kGridHeaderBytes, 0);
		for (size_t i = 0; i < 3; ++i)
		{
			f32(bytes, at + i * 4, grid.m_header.m_vPorigin[i]);
			f32(bytes, at + 12 + i * 4, grid.m_header.m_vRootCellSize[i]);
		}
		u32(bytes, at + 24, grid.m_header.m_nMaxLevel);
		u64(bytes, at + 32, grid.m_header.m_tStamp);
		if (!grid.m_vCell.empty())
		{
			const auto *data = reinterpret_cast<const uint8_t *>(grid.m_vCell.data());
			bytes.insert(bytes.end(), data, data + grid.m_vCell.size() * kCellBytes);
		}
	}

	inline void finish(std::vector<uint8_t> &bytes, uint32_t objects)
	{
		u32(bytes, 16, objects);
		u32(bytes, 20, static_cast<uint32_t>(bytes.size()));
	}
}
#endif
