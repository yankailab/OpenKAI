#ifndef OPENKAI_UTILITY_UTIL_CV_H
#define OPENKAI_UTILITY_UTIL_CV_H

#include "../Base/cv.h"
#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

namespace kai
{

	template <typename T>
	inline T rect2BB(cv::Rect rect)
	{
		T box;
		box.x() = rect.x;
		box.y() = rect.y;
		box.z() = rect.x + rect.width;
		box.w() = rect.y + rect.height;

		return box;
	}

	template <typename T>
	inline cv::Rect bb2Rect(T box)
	{
		cv::Rect rect;
		rect.x = box.x();
		rect.y = box.y();
		rect.width = box.z() - box.x();
		rect.height = box.w() - box.y();

		return rect;
	}

}

#endif
