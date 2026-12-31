// w_PCLFile.cpp
// Created on: Sept 3, 2020
// Author: yankai

#include "w_PCLFile.h"

#include <cerrno>
#include <cctype>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <limits>
#include <unistd.h>

namespace
{
	struct PLY_OUTPUT_FILE
	{
		~PLY_OUTPUT_FILE()
		{
			if (m_stream)
			{
				fclose(m_stream);
			}
			else if (m_descriptor >= 0)
			{
				close(m_descriptor);
			}
			if (m_created)
			{
				std::remove(m_path.c_str());
			}
		}

		std::string m_path;
		int m_descriptor = -1;
		FILE *m_stream = nullptr;
		bool m_created = false;
	};

	enum PLY_FORMAT
	{
		ply_format_unknown = 0,
		ply_format_ascii,
		ply_format_binary_little_endian,
		ply_format_binary_big_endian,
	};

	enum PLY_TYPE
	{
		ply_type_invalid = 0,
		ply_type_int8,
		ply_type_uint8,
		ply_type_int16,
		ply_type_uint16,
		ply_type_int32,
		ply_type_uint32,
		ply_type_float32,
		ply_type_float64,
	};

	struct PLY_PROPERTY
	{
		bool m_bList = false;
		std::string m_name;
		PLY_TYPE m_type = ply_type_invalid;
		PLY_TYPE m_typeCount = ply_type_invalid;
		PLY_TYPE m_typeItem = ply_type_invalid;
	};

	struct PLY_ELEMENT
	{
		std::string m_name;
		uint64_t m_count = 0;
		std::vector<PLY_PROPERTY> m_vProp;
	};

	struct PLY_VALUE
	{
		double m_value = 0.0;
		uint64_t m_raw = 0;
		PLY_TYPE m_type = ply_type_invalid;
	};

	bool fail(std::string *error, const std::string &message)
	{
		if (error)
		{
			*error = message;
		}
		return false;
	}

	bool ioError(std::string *error, const std::string &operation)
	{
		const int code = errno;
		return fail(error, operation + ": " + std::strerror(code));
	}

	std::string toLower(const std::string &text)
	{
		std::string result = text;
		for (char &c : result)
		{
			c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
		}

		return result;
	}

	void trimLineEnd(std::string *pS)
	{
		while (!pS->empty() && (pS->back() == '\r' || pS->back() == '\n'))
		{
			pS->pop_back();
		}
	}

	std::string u642str(uint64_t value)
	{
		std::stringstream ss;
		ss << value;
		return ss.str();
	}

	PLY_TYPE parseType(const std::string &text)
	{
		std::string typeName = toLower(text);

		if (typeName == "char" || typeName == "int8")
		{
			return ply_type_int8;
		}
		if (typeName == "uchar" || typeName == "uint8" || typeName == "unsigned_char")
		{
			return ply_type_uint8;
		}
		if (typeName == "short" || typeName == "int16")
		{
			return ply_type_int16;
		}
		if (typeName == "ushort" || typeName == "uint16" || typeName == "unsigned_short")
		{
			return ply_type_uint16;
		}
		if (typeName == "int" || typeName == "int32")
		{
			return ply_type_int32;
		}
		if (typeName == "uint" || typeName == "uint32" || typeName == "unsigned_int")
		{
			return ply_type_uint32;
		}
		if (typeName == "float" || typeName == "float32")
		{
			return ply_type_float32;
		}
		if (typeName == "double" || typeName == "float64")
		{
			return ply_type_float64;
		}

		return ply_type_invalid;
	}

	int typeSize(PLY_TYPE type)
	{
		switch (type)
		{
		case ply_type_int8:
		case ply_type_uint8:
			return 1;
		case ply_type_int16:
		case ply_type_uint16:
			return 2;
		case ply_type_int32:
		case ply_type_uint32:
		case ply_type_float32:
			return 4;
		case ply_type_float64:
			return 8;
		default:
			return 0;
		}
	}

	bool bIntegerType(PLY_TYPE type)
	{
		return type == ply_type_int8 ||
		       type == ply_type_uint8 ||
		       type == ply_type_int16 ||
		       type == ply_type_uint16 ||
		       type == ply_type_int32 ||
		       type == ply_type_uint32;
	}

	bool bSignedType(PLY_TYPE type)
	{
		return type == ply_type_int8 ||
			   type == ply_type_int16 ||
			   type == ply_type_int32;
	}

	bool parseDouble(const std::string &text, double *pV)
	{
		NULL_F(pV);

		char *pEnd = nullptr;
		errno = 0;
		const double value = strtod(text.c_str(), &pEnd);
		IF_F(pEnd == text.c_str());
		IF_F(*pEnd != 0);
		IF_F(errno == ERANGE);

		*pV = value;
		return true;
	}

	uint64_t bytesToUint(const uint8_t *pB, int nB, bool bLittleEndian)
	{
		uint64_t value = 0;

		if (bLittleEndian)
		{
			for (int i = nB - 1; i >= 0; i--)
			{
				value = (value << 8) | pB[i];
			}
		}
		else
		{
			for (int i = 0; i < nB; i++)
			{
				value = (value << 8) | pB[i];
			}
		}

		return value;
	}

	int64_t signExtend(uint64_t value, int nBit)
	{
		const uint64_t bitSign = 1ULL << (nBit - 1);
		if (value & bitSign)
		{
			return static_cast<int64_t>(value | (~0ULL << nBit));
		}

		return static_cast<int64_t>(value);
	}

	bool readAsciiValue(std::istream &is, PLY_TYPE type, PLY_VALUE *pV, std::string *pErr)
	{
		NULL_F(pV);
		std::string token;
		if (!(is >> token))
		{
			if (pErr)
			{
				*pErr = "Unexpected end of ASCII PLY data";
			}
			return false;
		}

		double value = 0.0;
		if (!parseDouble(token, &value))
		{
			if (pErr)
			{
				*pErr = "Invalid numeric value in ASCII PLY data: " + token;
			}
			return false;
		}

		pV->m_value = value;
		pV->m_type = type;
		if (bSignedType(type))
		{
			pV->m_raw = static_cast<uint64_t>(static_cast<int64_t>(value));
		}
		else
		{
			pV->m_raw = static_cast<uint64_t>(value);
		}

		return true;
	}

	bool readBinaryValue(std::istream &is, PLY_TYPE type, bool bLittleEndian, PLY_VALUE *pV,
	                     std::string *pErr)
	{
		NULL_F(pV);

		const int nB = typeSize(type);
		if (nB <= 0)
		{
			if (pErr)
			{
				*pErr = "Unsupported binary PLY property type";
			}
			return false;
		}

		uint8_t bytes[8] = {0};
		if (!is.read(reinterpret_cast<char *>(bytes), nB))
		{
			if (pErr)
			{
				*pErr = "Unexpected end of binary PLY data";
			}
			return false;
		}

		uint64_t raw = bytesToUint(bytes, nB, bLittleEndian);
		pV->m_raw = raw;
		pV->m_type = type;

		switch (type)
		{
		case ply_type_int8:
		case ply_type_int16:
		case ply_type_int32:
			pV->m_value = static_cast<double>(signExtend(raw, nB * 8));
			break;

		case ply_type_uint8:
		case ply_type_uint16:
		case ply_type_uint32:
			pV->m_value = static_cast<double>(raw);
			break;

		case ply_type_float32:
		{
			uint32_t rv = static_cast<uint32_t>(raw);
			float fv = 0.0f;
			memcpy(&fv, &rv, sizeof(float));
			pV->m_value = static_cast<double>(fv);
			break;
		}

		case ply_type_float64:
		{
			double dv = 0.0;
			memcpy(&dv, &raw, sizeof(double));
			pV->m_value = dv;
			break;
		}

		default:
			if (pErr)
			{
				*pErr = "Unsupported binary PLY property type";
			}
			return false;
		}

		return true;
	}

	bool readValue(std::istream &is, PLY_TYPE type, PLY_FORMAT format, PLY_VALUE *pV,
	               std::string *pErr)
	{
		if (format == ply_format_ascii)
		{
			return readAsciiValue(is, type, pV, pErr);
		}

		return readBinaryValue(is, type, format == ply_format_binary_little_endian, pV, pErr);
	}

	bool skipAsciiListItems(std::istream &is, uint64_t nItem, std::string *pErr)
	{
		std::string token;
		for (uint64_t i = 0; i < nItem; i++)
		{
			if (!(is >> token))
			{
				if (pErr)
				{
					*pErr = "Unexpected end of ASCII PLY list data";
				}
				return false;
			}
		}

		return true;
	}

	bool skipBinaryScalars(std::istream &is, PLY_TYPE type, uint64_t nItem, std::string *pErr)
	{
		const int nB = typeSize(type);
		if (nB <= 0)
		{
			if (pErr)
			{
				*pErr = "Unsupported binary PLY list item type";
			}
			return false;
		}

		const uint64_t nSkip = nItem * static_cast<uint64_t>(nB);
		if (nItem > 0 && nSkip / nItem != static_cast<uint64_t>(nB))
		{
			if (pErr)
			{
				*pErr = "Binary PLY list is too large to skip";
			}
			return false;
		}

		is.seekg(static_cast<std::streamoff>(nSkip), std::ios::cur);
		if (!is.good())
		{
			if (pErr)
			{
				*pErr = "Unexpected end of binary PLY list data";
			}
			return false;
		}

		return true;
	}

	bool skipProperty(std::istream &is, const PLY_PROPERTY &property, PLY_FORMAT format,
	                  std::string *pErr)
	{
		PLY_VALUE value;
		if (!property.m_bList)
		{
			return readValue(is, property.m_type, format, &value, pErr);
		}

		IF_F(!readValue(is, property.m_typeCount, format, &value, pErr));

		if (value.m_value < 0.0)
		{
			if (pErr)
			{
				*pErr = "Negative list count in PLY data";
			}
			return false;
		}

		const uint64_t nItem = static_cast<uint64_t>(value.m_value);
		if (format == ply_format_ascii)
		{
			return skipAsciiListItems(is, nItem, pErr);
		}

		return skipBinaryScalars(is, property.m_typeItem, nItem, pErr);
	}

	float clamp01(double v)
	{
		if (v < 0.0)
		{
			return 0.0f;
		}
		if (v > 1.0)
		{
			return 1.0f;
		}

		return static_cast<float>(v);
	}

	double colorMax(PLY_TYPE type)
	{
		switch (type)
		{
		case ply_type_int8:
			return 127.0;
		case ply_type_uint8:
			return 255.0;
		case ply_type_int16:
			return 32767.0;
		case ply_type_uint16:
			return 65535.0;
		case ply_type_int32:
			return 2147483647.0;
		case ply_type_uint32:
			return 4294967295.0;
		default:
			return 1.0;
		}
	}

	float normalizeColor(const PLY_VALUE &value)
	{
		double channel = value.m_value;
		if (bIntegerType(value.m_type))
		{
			channel /= colorMax(value.m_type);
		}
		else if (channel > 1.0)
		{
			channel /= 255.0;
		}

		return clamp01(channel);
	}

	void unpackRGB(uint32_t rgb, Eigen::Vector3f *pC)
	{
		NULL_(pC);

		pC->x() = static_cast<float>((rgb >> 16) & 0xFF) / 255.0f;
		pC->y() = static_cast<float>((rgb >> 8) & 0xFF) / 255.0f;
		pC->z() = static_cast<float>(rgb & 0xFF) / 255.0f;
	}

	bool setVertexScalar(const PLY_PROPERTY &property, const PLY_VALUE &value,
	                     kai::GEOMETRY_POINT *pPt)
	{
		NULL_F(pPt);

		std::string name = toLower(property.m_name);

		if (name == "x")
		{
			pPt->m_vP.x() = static_cast<float>(value.m_value);
			return true;
		}
		if (name == "y")
		{
			pPt->m_vP.y() = static_cast<float>(value.m_value);
			return true;
		}
		if (name == "z")
		{
			pPt->m_vP.z() = static_cast<float>(value.m_value);
			return true;
		}

		if (name == "red" || name == "r" || name == "diffuse_red")
		{
			pPt->m_vC.x() = normalizeColor(value);
			return true;
		}
		if (name == "green" || name == "g" || name == "diffuse_green")
		{
			pPt->m_vC.y() = normalizeColor(value);
			return true;
		}
		if (name == "blue" || name == "b" || name == "diffuse_blue")
		{
			pPt->m_vC.z() = normalizeColor(value);
			return true;
		}
		if (name == "rgb" || name == "rgba")
		{
			unpackRGB(static_cast<uint32_t>(value.m_raw), &pPt->m_vC);
			return true;
		}

		return false;
	}

	bool validateVertexElement(const PLY_ELEMENT &element, std::string *pErr)
	{
		bool bX = false;
		bool bY = false;
		bool bZ = false;

		for (const PLY_PROPERTY &property : element.m_vProp)
		{
			IF_CONT(property.m_bList);

			std::string name = toLower(property.m_name);
			if (name == "x")
			{
				bX = true;
			}
			else if (name == "y")
			{
				bY = true;
			}
			else if (name == "z")
			{
				bZ = true;
			}
		}

		if (!bX || !bY || !bZ)
		{
			if (pErr)
			{
				*pErr = "PLY vertex element does not contain x, y, z properties";
			}
			return false;
		}

		return true;
	}

	bool readVertexElement(std::istream &is,
	                       const PLY_ELEMENT &element,
	                       PLY_FORMAT format,
	                       std::vector<kai::GEOMETRY_POINT> *pVP,
	                       std::string *pErr)
	{
		NULL_F(pVP);
		IF_F(!validateVertexElement(element, pErr));

		if (element.m_count <= static_cast<uint64_t>(pVP->max_size() - pVP->size()))
		{
			pVP->reserve(pVP->size() + static_cast<size_t>(element.m_count));
		}

		for (uint64_t vertexIdx = 0; vertexIdx < element.m_count; vertexIdx++)
		{
			kai::GEOMETRY_POINT pt;
			pt.m_vP.setZero();
			pt.m_vC.setOnes();
			pt.m_tStamp = 1;

			for (const PLY_PROPERTY &property : element.m_vProp)
			{
				if (property.m_bList)
				{
					IF_F(!skipProperty(is, property, format, pErr));
					continue;
				}

				PLY_VALUE value;
				IF_F(!readValue(is, property.m_type, format, &value, pErr));
				setVertexScalar(property, value, &pt);
			}

			pVP->push_back(pt);
		}

		return true;
	}

	bool skipElement(std::istream &is, const PLY_ELEMENT &element, PLY_FORMAT format,
	                 std::string *pErr)
	{
		for (uint64_t i = 0; i < element.m_count; i++)
		{
			for (const PLY_PROPERTY &p : element.m_vProp)
			{
				IF_F(!skipProperty(is, p, format, pErr));
			}
		}

		return true;
	}

	bool readPlyHeader(std::istream &is,
	                   PLY_FORMAT *pFormat,
	                   std::vector<PLY_ELEMENT> *pVElem,
	                   std::string *pErr)
	{
		NULL_F(pFormat);
		NULL_F(pVElem);

		std::string line;
		if (!getline(is, line))
		{
			if (pErr)
			{
				*pErr = "Empty PLY file";
			}
			return false;
		}

		trimLineEnd(&line);
		if (line != "ply")
		{
			if (pErr)
			{
				*pErr = "Missing PLY magic header";
			}
			return false;
		}

		*pFormat = ply_format_unknown;
		pVElem->clear();
		bool bEndHeader = false;

		while (getline(is, line))
		{
			trimLineEnd(&line);
			std::stringstream ss(line);
			std::string cmd;
			ss >> cmd;
			cmd = toLower(cmd);

			if (cmd.empty() || cmd == "comment" || cmd == "obj_info")
			{
				continue;
			}

			if (cmd == "end_header")
			{
				bEndHeader = true;
				break;
			}

			if (cmd == "format")
			{
				std::string fmt;
				std::string version;
				ss >> fmt >> version;
				fmt = toLower(fmt);

				if (fmt == "ascii")
				{
					*pFormat = ply_format_ascii;
				}
				else if (fmt == "binary_little_endian")
				{
					*pFormat = ply_format_binary_little_endian;
				}
				else if (fmt == "binary_big_endian")
				{
					*pFormat = ply_format_binary_big_endian;
				}
				else
				{
					if (pErr)
					{
						*pErr = "Unsupported PLY format: " + fmt;
					}
					return false;
				}

				continue;
			}

			if (cmd == "element")
			{
				PLY_ELEMENT element;
				ss >> element.m_name >> element.m_count;
				element.m_name = toLower(element.m_name);

				if (element.m_name.empty() || ss.fail())
				{
					if (pErr)
					{
						*pErr = "Invalid PLY element declaration";
					}
					return false;
				}

				pVElem->push_back(element);
				continue;
			}

			if (cmd == "property")
			{
				if (pVElem->empty())
				{
					if (pErr)
					{
						*pErr = "PLY property appears before any element";
					}
					return false;
				}

				PLY_PROPERTY property;
				std::string type;
				ss >> type;
				type = toLower(type);

				if (type == "list")
				{
					std::string typeCount;
					std::string typeItem;
					ss >> typeCount >> typeItem >> property.m_name;

					property.m_bList = true;
					property.m_typeCount = parseType(typeCount);
					property.m_typeItem = parseType(typeItem);
					if (property.m_name.empty() ||
					    property.m_typeCount == ply_type_invalid ||
					    property.m_typeItem == ply_type_invalid)
					{
						if (pErr)
						{
							*pErr = "Invalid PLY list property declaration";
						}
						return false;
					}
				}
				else
				{
					ss >> property.m_name;
					property.m_bList = false;
					property.m_type = parseType(type);
					if (property.m_name.empty() || property.m_type == ply_type_invalid)
					{
						if (pErr)
						{
							*pErr = "Invalid PLY scalar property declaration";
						}
						return false;
					}
				}

				property.m_name = toLower(property.m_name);
				pVElem->back().m_vProp.push_back(property);
				continue;
			}
		}

		if (!bEndHeader)
		{
			if (pErr)
			{
				*pErr = "PLY header ended before end_header";
			}
			return false;
		}

		if (*pFormat == ply_format_unknown)
		{
			if (pErr)
			{
				*pErr = "PLY header has no format declaration";
			}
			return false;
		}

		return true;
	}

	bool readPlyFile(const std::string &fName,
	                 std::vector<kai::GEOMETRY_POINT> *pVP,
	                 std::string *pErr)
	{
		NULL_F(pVP);
		pVP->clear();

		std::ifstream is(fName, std::ios::binary);
		if (!is.is_open())
		{
			if (pErr)
			{
				*pErr = "Cannot open file";
			}
			return false;
		}

		PLY_FORMAT format = ply_format_unknown;
		std::vector<PLY_ELEMENT> vElem;
		IF_F(!readPlyHeader(is, &format, &vElem, pErr));

		for (const PLY_ELEMENT &e : vElem)
		{
			if (e.m_name == "vertex")
			{
				return readVertexElement(is, e, format, pVP, pErr);
			}

			IF_F(!skipElement(is, e, format, pErr));
		}

		if (pErr)
		{
			*pErr = "PLY file has no vertex element";
		}

		return false;
	}
}

namespace kai
{

	w_PCLFile::w_PCLFile()
	{
	}

	w_PCLFile::~w_PCLFile()
	{
	}

	bool w_PCLFile::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "vfName", m_vfName);

		return true;
	}

	bool w_PCLFile::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["vfName"] = m_vfName;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCLFile::link(InstanceMgr *pM)
	{
		if (!w_ModuleBase::link(pM))
		{
			return false;
		}

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		string name;
		jKv(*m_pJ, "d_PCLFrameOut", name);
		m_pPCLout =
		    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + name);

		return true;
	}

	bool w_PCLFile::check(void)
	{
		return m_pPCLout && w_ModuleBase::check();
	}

	void w_PCLFile::clear(void)
	{
		if (m_pPCLout)
		{
			m_pPCLout->set({});
		}
	}

	bool w_PCLFile::start(void)
	{
		NULL_F(m_pT);
		// Every transform edge is linked before the first cloud is published.
		IF_F(!open());
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCLFile::open(void)
	{
		IF_F(!m_pPCLout || m_vfName.empty());

		vector<GEOMETRY_POINT> vPoint;
		bool loaded = false;
		for (const string &f : m_vfName)
		{
			vector<GEOMETRY_POINT> vPointFile;
			string err;
			if (!readPlyFile(f, &vPointFile, &err))
			{
				LOG_E("PLY read failed: " + f + ", " + err);
				continue;
			}

			loaded = true;
			vPoint.insert(vPoint.end(), vPointFile.begin(), vPointFile.end());
			LOG_I("File: " + f + ", Npoints: " + u642str(vPointFile.size()));
		}

		if (!loaded)
		{
			return false;
		}

		const uint64_t stamp = getTns();
		const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
		for (GEOMETRY_POINT &point : vPoint)
		{
			point.m_vP = pose * point.m_vP;
			point.m_tStamp = stamp;
		}
		m_pPCLout->set(vPoint, stamp);
		return true;
	}

	bool w_PCLFile::savePLY(const string &path, const vector<GEOMETRY_POINT> &points,
	    string *error)
	{
		static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559,
		              "PLY output requires IEEE 754 float32");
		if (error)
		{
			error->clear();
		}
		try
		{
			const std::filesystem::path destination(path);
			if (path.empty() || path.find('\0') != string::npos || destination.filename().empty() ||
			    destination.filename() == "." || destination.filename() == "..")
			{
				return fail(error, "Invalid PLY destination path");
			}
			for (size_t i = 0; i < points.size(); ++i)
			{
				if (!points[i].m_vP.allFinite())
				{
					return fail(error, "Nonfinite PLY point at index " + std::to_string(i));
				}
			}

			// Keep the temporary file beside the destination so rename is atomic.
			PLY_OUTPUT_FILE output;
			output.m_path = (destination.parent_path() / ".openkai-ply-XXXXXX").string();
			output.m_descriptor = mkstemp(output.m_path.data());
			if (output.m_descriptor < 0)
			{
				return ioError(error, "Cannot create temporary PLY file");
			}
			output.m_created = true;
			output.m_stream = fdopen(output.m_descriptor, "wb");
			if (!output.m_stream)
			{
				return ioError(error, "Cannot open temporary PLY stream");
			}
			const string header =
			    "ply\nformat binary_little_endian 1.0\nelement vertex " +
			    std::to_string(points.size()) +
			    "\nproperty float x\nproperty float y\nproperty float z\nproperty uchar red\nproperty uchar green\nproperty uchar blue\nend_header\n";
			if (fwrite(header.data(), 1, header.size(), output.m_stream) != header.size())
			{
				return ioError(error, "Cannot write PLY header");
			}

			// Pack blocks without struct padding or dependence on host endianness.
			constexpr size_t kVertexBytes = 15;
			std::array<uint8_t, kVertexBytes * 4096> buffer;
			size_t used = 0;
			for (size_t pointIdx = 0; pointIdx < points.size(); ++pointIdx)
			{
				for (int axis = 0; axis < 3; ++axis)
				{
					uint32_t bits;
					const float value = points[pointIdx].m_vP[axis];
					std::memcpy(&bits, &value, sizeof(bits));
					for (int byte = 0; byte < 4; ++byte)
					{
						buffer[used++] = static_cast<uint8_t>(bits >> (8 * byte));
					}
				}
				for (int channel = 0; channel < 3; ++channel)
				{
					const float value = points[pointIdx].m_vC[channel];
					buffer[used++] = std::isfinite(value)
					        ? static_cast<uint8_t>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f)
					        : 255;
				}
				if (used == buffer.size())
				{
					if (fwrite(buffer.data(), 1, used, output.m_stream) != used)
					{
						return ioError(error, "Cannot write PLY vertices");
					}
					used = 0;
				}
			}
			if (used && fwrite(buffer.data(), 1, used, output.m_stream) != used)
			{
				return ioError(error, "Cannot write PLY vertices");
			}
			if (fflush(output.m_stream) != 0)
			{
				return ioError(error, "Cannot flush PLY file");
			}
			if (fsync(output.m_descriptor) != 0)
			{
				return ioError(error, "Cannot synchronize PLY file");
			}
			FILE *stream = output.m_stream;
			output.m_stream = nullptr;
			output.m_descriptor = -1; // fclose closes the descriptor even on failure.
			if (fclose(stream) != 0)
			{
				return ioError(error, "Cannot close PLY file");
			}
			if (std::rename(output.m_path.c_str(), path.c_str()) != 0)
			{
				return ioError(error, "Cannot replace PLY destination");
			}
			output.m_created = false;
			return true;
		}
		catch (const std::exception &cause)
		{
			return fail(error, string("Cannot save PLY: ") + cause.what());
		}
	}

	void w_PCLFile::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();
		}
	}

}
