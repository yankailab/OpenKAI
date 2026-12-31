#ifndef OPENKAI_UTILITY_UTIL_H
#define OPENKAI_UTILITY_UTIL_H

#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

namespace kai
{

#define OPENKAI_HIGH16(x) ((x >> 16) & 0x0000ffff)
#define OPENKAI_LOW16(x) (x & 0x0000ffff)
#define OPENKAI_MAKE32(x, y) (((((uint32_t)x) << 16) & 0xffff0000) | y)
#define OPENKAI_EQUAL(x, y, z) ((abs(x - y) <= z) ? true : false)

	template <typename T>
	inline T map(T x, T inMin, T inMax, T outMin, T outMax)
	{
		return (x - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
	}

	inline double dEarth(double lat1, double lon1, double lat2, double lon2)
	{
		double p = 0.017453292519943295; // Math.PI / 180
		double a = 0.5 - cos((lat2 - lat1) * p) * 0.5 +
		           cos(lat1 * p) * cos(lat2 * p) *
					   (1 - cos((lon2 - lon1) * p)) * 0.5;

		return 12742000.0 * asin(sqrt(a)); // 2 * R; R = 6371000 m
	}

	inline double normRand(void)
	{
		return (static_cast<double>(rand())) / (static_cast<double>(RAND_MAX));
	}

	inline string uuid(void)
	{
		uuid_t uuid;
		uuid_generate(uuid);

		char cUuid[64];
		uuid_unparse(uuid, cUuid);
		string strUuid = cUuid;

		return strUuid;
	}

	template <typename T>
	bool bInRange(T v, T a, T b)
	{
		IF_F(v < a);
		IF_F(v > b);

		return true;
	}

	template <typename T>
	inline int sign(T v)
	{
		return ((v >= 0) << 1) - 1;
	}

	template <typename T>
	inline T small(T a, T b)
	{
		if (a > b)
		{
			return b;
		}
		return a;
	}

	template <typename T>
	inline T big(T a, T b)
	{
		if (a > b)
		{
			return a;
		}
		return b;
	}

	template <typename T>
	inline T hdg(T deg)
	{
		while (deg >= 360)
		{
			deg -= 360;
		}

		while (deg < 0)
		{
			deg += 360;
		}

		return deg;
	}

	template <typename T>
	inline T dHdg(T hFrom, T hTo)
	{
		hFrom = hdg(hFrom);
		hTo = hdg(hTo);

		T d = hTo - hFrom;

		if (d > 180)
		{
			d -= 360;
		}
		else if (d < -180)
		{
			d += 360;
		}

		return d;
	}

	inline double bearing(double lat1, double lon1, double lat2, double lon2)
	{
		lat1 *= kRadPerDeg;
		lon1 *= kRadPerDeg;
		lat2 *= kRadPerDeg;
		lon2 *= kRadPerDeg;

		double dLon = lon2 - lon1;
		double y = sin(dLon) * cos(lat2);
		double x = cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(dLon);

		double bearing = atan2(y, x);
		bearing *= RAD_2_DEG;
		bearing = hdg(bearing);
		//    bearing = 360 - bearing; // count degrees counter-clockwise - remove to make clockwise

		return bearing;
	}

	template <typename T>
	inline T bbExpand(T &bb, float k)
	{
		float s = abs(1.0 - k) * 0.5;
		float dW = (bb.z() - bb.x()) * s;
		float dH = (bb.w() - bb.y()) * s;

		T bounds = bb;

		if (k > 1.0)
		{
			bounds.x() -= dW;
			bounds.y() -= dH;
			bounds.z() += dW;
			bounds.w() += dH;
		}
		else
		{
			bounds.x() += dW;
			bounds.y() += dH;
			bounds.z() -= dW;
			bounds.w() -= dH;
		}

		return bounds;
	}

	template <typename T>
	inline T bbScale(T bb, float kx, float ky)
	{
		T v;
		v.x() = bb.x() * kx;
		v.y() = bb.y() * ky;
		v.z() = bb.z() * kx;
		v.w() = bb.w() * ky;
		return v;
	}

	template <typename T>
	inline bool bOverlap(T &pA, T &pB)
	{
		IF_F(pA.z() < pB.x() || pA.x() > pB.z());
		IF_F(pA.w() < pB.y() || pA.y() > pB.w());

		return true;
	}

	template <typename T>
	inline T constrain(T v, T a, T b)
	{
		T min;
		T max;
		if (a < b)
		{
			min = a;
			max = b;
		}
		else
		{
			max = a;
			min = b;
		}

		if (v > max)
		{
			v = max;
		}
		else if (v < min)
		{
			v = min;
		}

		return v;
	}

	template <typename T>
	inline T bOdd(T v)
	{
		return v & 1;
	}

	template <typename T>
	inline T bEven(T v)
	{
		return 1 - (v & 1);
	}

	inline void packInt16(void *pB, int16_t v, bool bOrder = true)
	{
		if (bOrder)
		{
			v = static_cast<int16_t>(htons(static_cast<uint16_t>(v)));
		}

		memcpy(pB, &v, sizeof(int16_t));
	}

	inline int16_t unpackInt16(const void *pB, bool bOrder = true)
	{
		int16_t v = 0;
		memcpy(&v, pB, sizeof(int16_t));

		if (bOrder)
		{
			v = static_cast<int16_t>(ntohs(static_cast<uint16_t>(v)));
		}

		return v;
	}

	inline void packUint16(void *pB, uint16_t v, bool bOrder = true)
	{
		if (bOrder)
		{
			v = htons(v);
		}

		memcpy(pB, &v, sizeof(uint16_t));
	}

	inline uint16_t unpackUint16(const void *pB, bool bOrder = true)
	{
		uint16_t v = 0;
		memcpy(&v, pB, sizeof(uint16_t));

		if (bOrder)
		{
			v = ntohs(v);
		}

		return v;
	}

	inline void packInt32(void *pB, int32_t v, bool bOrder = true)
	{
		if (bOrder)
		{
			v = static_cast<int32_t>(htonl(static_cast<uint32_t>(v)));
		}

		memcpy(pB, &v, sizeof(int32_t));
	}

	inline int32_t unpackInt32(const void *pB, bool bOrder = true)
	{
		int32_t v = 0;
		memcpy(&v, pB, sizeof(int32_t));

		if (bOrder)
		{
			v = static_cast<int32_t>(ntohl(static_cast<uint32_t>(v)));
		}

		return v;
	}

	inline void packUint32(void *pB, uint32_t v, bool bOrder = true)
	{
		if (bOrder)
		{
			v = htonl(v);
		}

		memcpy(pB, &v, sizeof(uint32_t));
	}

	inline uint32_t unpackUint32(const void *pB, bool bOrder = true)
	{
		uint32_t v = 0;
		memcpy(&v, pB, sizeof(uint32_t));

		if (bOrder)
		{
			v = ntohl(v);
		}

		return v;
	}

	inline void f2b(uint8_t *pB, float f)
	{
		uint8_t *pF = reinterpret_cast<uint8_t *>(&f);

		for (uint8_t i = 0; i < sizeof(float); i++)
		{
			*pB = *pF;
			pF++;
			pB++;
		}
	}

	inline uint16_t swapUint16(uint16_t val)
	{
		return (val << 8) | (val >> 8);
	}

	inline int16_t swapInt16(int16_t val)
	{
		return (val << 8) | ((val >> 8) & 0xFF);
	}

	inline uint32_t swapUint32(uint32_t val)
	{
		val = ((val << 8) & 0xFF00FF00) | ((val >> 8) & 0xFF00FF);
		return (val << 16) | (val >> 16);
	}

	inline int32_t swapInt32(int32_t val)
	{
		val = ((val << 8) & 0xFF00FF00) | ((val >> 8) & 0xFF00FF);
		return (val << 16) | ((val >> 16) & 0xFFFF);
	}

	inline int64_t swapInt64(int64_t val)
	{
		val = ((val << 8) & 0xFF00FF00FF00FF00ULL) | ((val >> 8) & 0x00FF00FF00FF00FFULL);
		val = ((val << 16) & 0xFFFF0000FFFF0000ULL) | ((val >> 16) & 0x0000FFFF0000FFFFULL);
		return (val << 32) | ((val >> 32) & 0xFFFFFFFFULL);
	}

	inline uint64_t swapUint64(uint64_t val)
	{
		val = ((val << 8) & 0xFF00FF00FF00FF00ULL) | ((val >> 8) & 0x00FF00FF00FF00FFULL);
		val = ((val << 16) & 0xFFFF0000FFFF0000ULL) | ((val >> 16) & 0x0000FFFF0000FFFFULL);
		return (val << 32) | (val >> 32);
	}

	inline uint8_t checksum(uint8_t *pB, int n)
	{
		NULL_F(pB);

		uint32_t s = 0;
		for (int i = 0; i < n; i++)
		{
			s += pB[i];
		}
		s &= 0xFF;
		s = 0xFF - s;
		return s;
	}

	inline uint8_t crc8(const uint8_t *pD, int nB)
	{
		char crc = 0x00;
		char extract;
		char sum;
		for (int i = 0; i < nB; i++)
		{
			extract = pD[i];
			for (char tempI = 8; tempI; tempI--)
			{
				sum = (crc ^ extract) & 0x01;
				crc >>= 1;
				if (sum)
				{
					crc ^= 0x8C;
				}
				extract >>= 1;
			}
		}

		return crc;
	}

	inline uint8_t crc8Maxim(uint8_t *pD, uint8_t nB)
	{
		uint8_t crc = 0x00;

		while (nB--)
		{
			crc ^= *pD++;
			for (int i = 0; i < 8; i++)
			{
				if (crc & 0x01)
				{
					crc = (crc >> 1) ^ 0x8c;
				}
				else
				{
					crc >>= 1;
				}
			}
		}

		return crc;
	}

	constexpr int kPopenRead = 0;
	constexpr int kPopenWrite = 1;

	inline pid_t popen2(const char *command, int *infp, int *outfp)
	{
		int pStdin[2];
		int pStdout[2];
		pid_t pid;

		if (pipe(pStdin) != 0 || pipe(pStdout) != 0)
		{
			return -1;
		}

		pid = fork();

		if (pid < 0)
		{
			return pid;
		}
		if (pid == 0)
		{
			close(pStdin[kPopenWrite]);
			dup2(pStdin[kPopenRead], kPopenRead);
			close(pStdout[kPopenRead]);
			dup2(pStdout[kPopenWrite], kPopenWrite);

			execl("/bin/sh", "sh", "-c", command, nullptr);
			perror("execl");
			exit(1);
		}

		if (infp == nullptr)
		{
			close(pStdin[kPopenWrite]);
		}
		else
		{
			*infp = pStdin[kPopenWrite];
		}

		if (outfp == nullptr)
		{
			close(pStdout[kPopenRead]);
		}
		else
		{
			*outfp = pStdout[kPopenRead];
		}

		return pid;
	}

	inline bool bEqual(uint8_t *pA, uint8_t *pB, int n)
	{
		NULL_F(pA);
		NULL_F(pB);

		for (int i = 0; i < n; i++)
		{
			IF_F(pA[i] != pB[i]);
		}

		return true;
	}

}
#endif
