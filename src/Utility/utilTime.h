#ifndef OPENKAI_UTILITY_UTIL_TIME_H
#define OPENKAI_UTILITY_UTIL_TIME_H

#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

#include <cstdint>
#include <ctime>
#include <cstdio>
#include <string>

namespace kai
{

	inline uint64_t getTbootMs(void)
	{
		struct timespec ts;
		clock_gettime(CLOCK_BOOTTIME, &ts);

		return static_cast<uint64_t>(ts.tv_sec) * kMsPerSec + ts.tv_nsec / kNsPerMs;
	}

	inline uint64_t getTns(void)
	{
		struct timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts);

		return static_cast<uint64_t>(ts.tv_sec) * kNsPerSec + ts.tv_nsec;
	}

	inline bool bExpired(uint64_t tStamp, uint64_t tExpire)
	{
		return tStamp <= tExpire;
	}

	inline string tFormat(void)
	{
		time_t timer;
		char buffer[26];
		struct tm *tmInfo;
		time(&timer);
		tmInfo = localtime(&timer);
		strftime(buffer, 26, "%Y-%m-%d_%H-%M-%S", tmInfo);
		puts(buffer);

		string str = buffer;
		return str;
	}

	template <typename T>
	inline T nsec2sec(uint64_t nsec)
	{
		return (static_cast<T>(nsec)) * kSecPerNs;
	}

	template <typename T>
	inline uint64_t sec2nsec(T sec)
	{
		return static_cast<uint64_t>(sec * kNsPerSec);
	}

}
#endif
