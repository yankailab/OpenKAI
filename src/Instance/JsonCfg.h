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
bool jKv(const nlohmann::json &node, const std::string &key, T &value, bool bLog = false)
{
	if (!node.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return false;
	}

	auto it = node.find(key);
	if (it == node.end())
	{
		if (bLog)
		{
			LOG(INFO) << "Cannot find: " + key;
		}
		return false;
	}

	try
	{
		value = it->get<T>();
		return true;
	}
	catch (const nlohmann::json::type_error &cause)
	{
		if (bLog)
		{
			LOG(INFO) << "Type error: " + key + ": " + std::string(cause.what());
		}
		return false;
	}
	catch (const nlohmann::json::out_of_range &cause)
	{
		if (bLog)
		{
			LOG(INFO) << "Out-of-range: " + key + ": " + std::string(cause.what());
		}
		return false;
	}
	catch (const nlohmann::json::exception &cause)
	{
		if (bLog)
		{
			LOG(INFO) << "JSON exception: " + key + ": " + std::string(cause.what());
		}
		return false;
	}

	return true;
}

template <typename T1, typename T2>
bool jKv(const nlohmann::json &node, const std::string &key, T2 &value, bool bLog = false)
{
	std::vector<T1> vT;
	if (jKv(node, key, vT, bLog))
	{
		value = vT;
		return true;
	}

	return false;
}

// Copy only supplied coefficients, preserving defaults for short config arrays.
template <typename T1, typename Scalar, int rowCount, int options, int maxRows, int maxCols>
bool jKv(const nlohmann::json &node, const std::string &key,
	Eigen::Matrix<Scalar, rowCount, 1, options, maxRows, maxCols> &value, bool bLog = false)
{
	std::vector<T1> values;
	IF_F(!jKv(node, key, values, bLog));

	const auto count = std::min(values.size(), static_cast<size_t>(value.size()));
	for (size_t i = 0; i < count; ++i)
	{
		value[static_cast<Eigen::Index>(i)] = static_cast<Scalar>(values[i]);
	}

	return true;
}

template <typename T>
bool jKv(const nlohmann::json &node, const std::string &key, std::optional<T> &value)
{
	IF_F(!node.is_object() || !node.contains(key));
	if (node.at(key).is_null())
	{
		value.reset();
		return true;
	}

	T configured{};
	if (!::jKv(node, key, configured))
	{
		throw std::invalid_argument("Invalid Orbbec option: " + key);
	}
	value = configured;
	return true;
}

inline nlohmann::json *jK(nlohmann::json &node, const std::string &key, bool bLog = false)
{
	if (!node.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return nullptr;
	}

	auto it = node.find(key);
	if (it == node.end())
	{
		if (bLog)
		{
			LOG(INFO) << "Cannot find: " + key;
		}
		return nullptr;
	}

	return &(*it);
}

inline const nlohmann::json *jK(const nlohmann::json &node, const std::string &key,
                                bool bLog = false)
{
	if (!node.is_object())
	{
		if (bLog)
		{
			LOG(INFO) << "JSON is not an object: " + key;
		}
		return nullptr;
	}

	auto it = node.find(key);
	if (it == node.end())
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
		bool parseStr(const string &text);
		void setJson(const json &node);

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
