#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_PCL_FRAME_TO_OPEN3_D_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_REGISTRATION_PCL_FRAME_TO_OPEN3_D_H

#include "../../../../DataObject/d_PCLFrame.h"

#include <open3d/geometry/PointCloud.h>
#include <vector>

namespace kai
{
	inline open3d::geometry::PointCloud pclFrameToOpen3D(d_PCLFrame &frame)
	{
		vector<GEOMETRY_POINT> points;
		frame.get(points, 0);
		open3d::geometry::PointCloud cloud;
		cloud.points_.reserve(points.size());
		cloud.colors_.reserve(points.size());
		for (const GEOMETRY_POINT &point : points)
		{
			cloud.points_.push_back(point.m_vP.cast<double>());
			cloud.colors_.push_back(point.m_vC.cast<double>());
		}
		return cloud;
	}
}

#endif
