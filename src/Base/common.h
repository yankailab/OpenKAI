#ifndef OPENKAI_BASE_COMMON_H
#define OPENKAI_BASE_COMMON_H

#ifdef USE_OPEN3D
#include "open3d.h"
#endif

#ifdef USE_OPENCV
#include "cv.h"
#endif

#ifdef USE_GLOG
#include <glog/logging.h>
#endif

#include <Eigen/Dense>
namespace kai
{
	using Eigen::AngleAxisf;
	using Eigen::Isometry3d;
	using Eigen::Isometry3f;
	using Eigen::Quaterniond;
	using Eigen::Translation3f;
	using Eigen::Vector2d;
	using Eigen::Vector2f;
	using Eigen::Vector2i;
	using Eigen::Vector3d;
	using Eigen::Vector3f;
	using Eigen::Vector3i;
	using Eigen::Vector4d;
	using Eigen::Vector4f;
	using Eigen::Vector4i;
}

#include "platform.h"
#include "macro.h"
#include "constant.h"
#include "../Primitive/RingBuffer.h"
#include "../Utility/util.h"
#include "../Utility/utilTime.h"
#include "../Utility/utilEvent.h"
#include "../Utility/utilStr.h"

#endif

