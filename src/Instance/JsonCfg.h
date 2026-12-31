#ifndef OPENKAI_INSTANCE_JSON_CFG_H
#define OPENKAI_INSTANCE_JSON_CFG_H

#include "../Base/common.h"
#include "../Dependencies/json.h"
#include "../Base/macro.h"

#include <optional>
#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

namespace kai
{
	using nlohmann::json;
}

template <typename T>
bool jKv(const nlohmann::json &j, const std::string &key, T &v, bool bLog = false)
{
	if (!j.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return false;
	}

	auto it = j.find(key);
	if (it == j.end())
	{
		if (bLog)
		{
			LOG(INFO) << "Cannot find: " + key;
		}
		return false;
	}

	try
	{
		v = it->get<T>();
		return true;
	}
	catch (const nlohmann::json::type_error &e)
	{
		if (bLog)
		{
			LOG(INFO) << "Type error: " + key + ": " + std::string(e.what());
		}
		return false;
	}
	catch (const nlohmann::json::out_of_range &e)
	{
		if (bLog)
		{
			LOG(INFO) << "Out-of-range: " + key + ": " + std::string(e.what());
		}
		return false;
	}
	catch (const nlohmann::json::exception &e)
	{
		if (bLog)
		{
			LOG(INFO) << "JSON exception: " + key + ": " + std::string(e.what());
		}
		return false;
	}

	return true;
}

template <typename T1, typename T2>
bool jKv(const nlohmann::json &j, const std::string &key, T2 &v, bool bLog = false)
{
	std::vector<T1> vT;
	if (jKv(j, key, vT, bLog))
	{
		v = vT;
		return true;
	}

	return false;
}

// Copy only supplied coefficients, preserving defaults for short config arrays.
template <typename T1, typename Scalar, int rowCount, int options, int maxRows, int maxCols>
bool jKv(const nlohmann::json &j, const std::string &key,
	Eigen::Matrix<Scalar, rowCount, 1, options, maxRows, maxCols> &v, bool bLog = false)
{
	std::vector<T1> values;
	IF_F(!jKv(j, key, values, bLog));

	const auto n = std::min(values.size(), static_cast<size_t>(v.size()));
	for (size_t i = 0; i < n; ++i)
	{
		v[static_cast<Eigen::Index>(i)] = static_cast<Scalar>(values[i]);
	}

	return true;
}

template <typename T>
bool jKv(const nlohmann::json &j, const std::string &key, std::optional<T> &value)
{
	IF_F(!j.is_object() || !j.contains(key));
	if (j.at(key).is_null())
	{
		value.reset();
		return true;
	}

	T configured{};
	if (!::jKv(j, key, configured))
	{
		throw std::invalid_argument("Invalid Orbbec option: " + key);
	}
	value = configured;
	return true;
}

inline nlohmann::json *jK(nlohmann::json &j, const std::string &key, bool bLog = false)
{
	if (!j.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return nullptr;
	}

	auto it = j.find(key);
	if (it == j.end())
	{
		if (bLog)
		{
			LOG(INFO) << "Cannot find: " + key;
		}
		return nullptr;
	}

	return &(*it);
}

inline const nlohmann::json *jK(const nlohmann::json &j, const std::string &key, bool bLog = false)
{
	if (!j.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return nullptr;
	}

	auto it = j.find(key);
	if (it == j.end())
	{
		if (bLog)
		{
			LOG(INFO) << "Cannot find: " + key;
		}
		return nullptr;
	}

	return &(*it);
}

namespace kai
{

	class JsonCfg
	{
	public:
		JsonCfg(void);
		~JsonCfg(void);

		// input
		bool readFromFile(const string &fName);
		bool parseStr(const string &s);
		void setJson(const json &j);

		// output
		bool saveToFile(const string &fName = "");
		json *getJson(void);
		string getStr(void);
		string getFileName(void) const;
		void setNdumpSpace(int nD);

	protected:
		void delComment(string *pStr);

	protected:
		string m_name = ""; // .json file name

		json m_json;
		int m_nDumpSpace = 4;
	};

}
#endif
