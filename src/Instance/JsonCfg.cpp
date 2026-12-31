#include "JsonCfg.h"
#include "JsonOrder.h"
#include "../Utility/utilFile.h"

namespace kai
{

	// Keep json::dump in the same translation unit as the parser. Moving its
	// instantiation changes the weak symbols in optimized builds.
	string dumpJsonValue(const json &node, int indent)
	{
		return node.dump(indent);
	}

	JsonCfg::JsonCfg(void)
	{
	}

	JsonCfg::~JsonCfg(void)
	{
	}

	bool JsonCfg::readFromFile(const string &fName)
	{
		string jStr;
		IF_F(!readFile(fName, &jStr));
		IF_F(!parseStr(jStr));

		m_name = fName;
		return true;
	}

	bool JsonCfg::parseStr(const string &text)
	{
		string jStr = text;
		delComment(&jStr);

		m_json.clear();

		try
		{
			m_json = json::parse(jStr);
		}
		catch (const json::parse_error &cause)
		{
			std::cerr << "Parse error: " << cause.what() << "\n";
			return false;
		}

		return true;
	}

	void JsonCfg::setJson(const json &node)
	{
		m_json = node;
	}

	bool JsonCfg::saveToFile(const string &fName)
	{
		string fileName = fName;
		if (fileName.empty())
		{
			fileName = m_name;
		}
		IF_F(fileName.empty());

		const string jStr = JsonOrder::dumpConfig(m_json, m_nDumpSpace);
		IF_F(!writeFile(fileName, jStr));

		return true;
	}

	json *JsonCfg::getJson(void)
	{
		return &m_json;
	}

	string JsonCfg::getStr(void)
	{
		return JsonOrder::dumpConfig(m_json, m_nDumpSpace);
	}

	string JsonCfg::getFileName(void) const
	{
		return m_name;
	}

	void JsonCfg::setNdumpSpace(int nD)
	{
		IF_(nD <= 0);
		m_nDumpSpace = nD;
	}

	void JsonCfg::delComment(string *pStr)
	{
		NULL_(pStr);

		std::string::size_type cFrom;
		std::string::size_type cTo;
		string commentFrom = "/*";
		string commentTo = "*/";

		cFrom = pStr->find(commentFrom);
		while (cFrom != std::string::npos)
		{
			cTo = pStr->find(commentTo, cFrom + commentFrom.length());
			if (cTo == std::string::npos)
			{
				cTo = pStr->length() - commentTo.length();
			}

			pStr->erase(cFrom, cTo - cFrom + commentTo.length());
			cFrom = pStr->find(commentFrom);
		}
	}

}
