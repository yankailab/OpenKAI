#ifndef OPENKAI_SENSOR_DISTANCE_DISTANCE_POINT_H
#define OPENKAI_SENSOR_DISTANCE_DISTANCE_POINT_H

#include "../../DataObject/d_PCLStream.h"

#include <cmath>
#include <cstdint>

namespace kai
{
	inline GEOMETRY_POINT distancePoint(float distanceM, float amplitude, int iDiv, int nDiv,
		float fovH, const Vector2f &vRange, uint64_t tStamp)
	{
		GEOMETRY_POINT point;
		point.m_vC.x() = amplitude;
		if (iDiv < 0 || iDiv >= nDiv || !std::isfinite(distanceM) ||
			distanceM < 0 || distanceM < vRange.x() || distanceM >= vRange.y())
		{
			return point;
		}

		// Meters in the horizontal XY plane, +X forward. Use division centers
		// so a single beam points forward regardless of the configured FOV.
		const float angle = ((iDiv + 0.5f) / nDiv - 0.5f) * fovH * kRadPerDeg;
		point.m_vP = Vector3f(distanceM * std::cos(angle), distanceM * std::sin(angle), 0);
		point.m_tStamp = tStamp;
		return point;
	}
}

#endif
