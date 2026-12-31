#ifndef OPENKAI_UTILITY_UTIL_FILE_H
#define OPENKAI_UTILITY_UTIL_FILE_H

#include "../Base/platform.h"
#include "../Base/macro.h"
#include "../Base/constant.h"

#include <fstream>
#include <ios>
#include <string>

namespace kai
{
	inline bool readFile(const string &fName, string *pStr, string delim = "")
	{
		NULL_F(pStr);

		std::fstream file;
		file.open(fName.c_str(), std::ios::in);
		IF_F(!file.is_open());
		file.seekg(0, std::ios_base::beg);

		*pStr = "";
		while (file && !file.eof())
		{
			string line;
			getline(file, line);
			*pStr += line + delim;
		}

		file.close();

		return true;
	}

	inline bool writeFile(const string &fName, const string &str)
	{
		std::fstream file;
		file.open(fName.c_str(), std::ios::out);
		IF_F(!file.is_open());

		file.seekg(0, std::ios_base::beg);

		IF_F(!file.write(str.c_str(), str.length()));

		file.flush();
		const bool bFlushed = file.good();
		file.close();

		return bFlushed && file.good();
	}
}
#endif