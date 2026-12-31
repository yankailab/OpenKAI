#ifndef OPENKAI_UTILITY_UTIL_FILE_H
#define OPENKAI_UTILITY_UTIL_FILE_H

#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

#include <fstream>
#include <string>

namespace kai
{
	inline bool readFile(const string &fName, string *pStr, string delim = "")
	{
		NULL_F(pStr);

		std::fstream f;
		f.open(fName.c_str(), std::ios::in);
		IF_F(!f.is_open());
		f.seekg(0, std::ios_base::beg);

		*pStr = "";
		while (f && !f.eof())
		{
			string s;
			getline(f, s);
			*pStr += s + delim;
		}

		f.close();

		return true;
	}

	inline bool writeFile(const string &fName, const string &str)
	{
		std::fstream f;
		f.open(fName.c_str(), std::ios::out);
		IF_F(!f.is_open());

		f.seekg(0, std::ios_base::beg);

		IF_F(!f.write(str.c_str(), str.length()));

		f.flush();
		const bool bFlushed = f.good();
		f.close();

		return bFlushed && f.good();
	}
}
#endif