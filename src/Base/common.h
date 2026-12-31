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
using namespace Eigen;

#include "platform.h"
#include "macro.h"
#include "constant.h"
#include "../Primitive/RingBuffer.h"
#include "../Utility/util.h"
#include "../Utility/utilTime.h"
#include "../Utility/utilEvent.h"
#include "../Utility/utilStr.h"

#endif

