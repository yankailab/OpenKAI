#ifndef OPENKAI_UTILITY_UTIL_STR_H
#define OPENKAI_UTILITY_UTIL_STR_H

#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

#include <cstddef>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

inline std::string deleteNonASCII(const char *pStr)
{
	std::string asc = "";
	if (!pStr)
	{
		return asc;
	}

	int i = 0;
	while (pStr[i] != 0)
	{
		char c = pStr[i++];
		IF_CONT(c < 0);
		IF_CONT(c >= 128);
		asc += c;
	}
	return asc;
}

inline std::string deleteNonNumber(const char *pStr)
{
	std::string asc = "";
	if (!pStr)
	{
		return asc;
	}

	int i = 0;
	while (pStr[i] != 0)
	{
		char c = pStr[i++];
		IF_CONT(c < 48);
		IF_CONT(c > 57);
		asc += c;
	}
	return asc;
}

inline std::string replace(std::string str, const std::string &strF, const std::string &strR)
{
	return str.replace(str.find(strF), strF.length(), strR);
}

inline std::string getFileDir(std::string file)
{
	return file.erase(file.find_last_of('/') + 1, std::string::npos);
}

inline std::string checkDirName(std::string &dir)
{
	if (dir.at(dir.length() - 1) != '/')
	{
		dir.push_back('/');
	}

	return dir;
}

inline std::string getFileExt(std::string &file)
{
	size_t extPos = file.find_last_of(".");
	if (extPos == std::string::npos)
	{
		return "";
	}
	return file.substr(extPos);
}

constexpr int kUtilBufferSize = 64;

inline std::string i2str(int v)
{
	char buf[kUtilBufferSize];
	snprintf(buf, kUtilBufferSize, "%d", v);
	return std::string(buf);
}

inline std::string li2str(long v)
{
	char buf[kUtilBufferSize];
	snprintf(buf, kUtilBufferSize, "%ld", v);
	return std::string(buf);
}

inline std::string f2str(float v)
{
	char buf[kUtilBufferSize];
	snprintf(buf, kUtilBufferSize, "%.3f", v);
	return std::string(buf);
}

inline std::string f2str(float v, int nDigit)
{
	char buf[kUtilBufferSize];
	std::string format = "%." + i2str(nDigit) + "f";
	snprintf(buf, kUtilBufferSize, format.c_str(), static_cast<float>(v));
	return std::string(buf);
}

inline std::string lf2str(double v)
{
	char buf[kUtilBufferSize];
	snprintf(buf, kUtilBufferSize, "%.3f", static_cast<double>(v));
	return std::string(buf);
}

inline std::string lf2str(double v, int nDigit)
{
	char buf[kUtilBufferSize];
	std::string format = "%." + i2str(nDigit) + "f";
	snprintf(buf, kUtilBufferSize, format.c_str(), static_cast<double>(v));
	return std::string(buf);
}

inline void trimJson(std::string *pStr)
{
	unsigned int idx = pStr->rfind('}', pStr->size()) + 1;
	if (pStr->size() > idx)
	{
		pStr->erase(idx);
	}

	idx = pStr->find('{', 0);
	if (idx != std::string::npos && idx > 0)
	{
		pStr->erase(0, idx - 1);
	}
}

inline std::vector<std::string> splitBy(std::string str, char c)
{
	std::vector<std::string> v;
	std::string buf = "";
	std::stringstream ss;

	ss << str;
	while (getline(ss, buf, c))
	{
		v.push_back(buf);
	}

	return v;
}

#endif
