// w_PCMerge.cpp
// Created on: May 24, 2020
// Author: yankai

#include "w_PCMerge.h"

#include <cmath>
#include <unordered_map>

namespace kai
{
	namespace
	{
		struct MergeVoxel
		{
			bool set(const Vector3f &position, float size)
			{
				const Eigen::Vector3d index = (position.cast<double>() / size).array().floor();
				// Strict bounds avoid conversion overflow at rounded INT64_MAX.
				const double limit = static_cast<double>(INT64_MAX);
				if (!index.allFinite() || (index.array() <= -limit).any() ||
				    (index.array() >= limit).any())
				{
					return false;
				}
				m_x = static_cast<int64_t>(index.x());
				m_y = static_cast<int64_t>(index.y());
				m_z = static_cast<int64_t>(index.z());
				return true;
			}

			bool operator==(const MergeVoxel &other) const
			{
				return m_x == other.m_x && m_y == other.m_y && m_z == other.m_z;
			}

			int64_t m_x = 0;
			int64_t m_y = 0;
			int64_t m_z = 0;
		};

		struct MergeVoxelHash
		{
			size_t operator()(const MergeVoxel &voxel) const
			{
				size_t hash = std::hash<int64_t>{}(voxel.m_x);
				hash ^= std::hash<int64_t>{}(voxel.m_y) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
				hash ^= std::hash<int64_t>{}(voxel.m_z) + 0x9e3779b9 + (hash << 6) + (hash >> 2);
				return hash;
			}
		};
	}

	w_PCMerge::w_PCMerge()
	{
	}

	w_PCMerge::~w_PCMerge()
	{
	}

	bool w_PCMerge::loadConfig(void)
	{
		IF_F(!this->w_ModuleBase::loadConfig());
		const json &config = *m_pJ;

		jKv(config, "rVoxel", m_rVoxel);
		IF_Le_F(!std::isfinite(m_rVoxel) || m_rVoxel < 0.0f, "Invalid rVoxel");
		return true;
	}

	bool w_PCMerge::saveConfig(bool bExport)
	{
		IF_F(!w_ModuleBase::saveConfig(false));

		json &config = *m_pJ;
		config["rVoxel"] = m_rVoxel;

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_PCMerge::link(InstanceMgr *pM)
	{
		IF_F(!this->w_ModuleBase::link(pM));

		string tfName;
		jKv(*m_pJ, "w_TransformRigid", tfName);
		m_pTf =
		    dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
		IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

		const json &config = *m_pJ;

		string outputName;
		jKv(config, "d_PCLFrameOut", outputName);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(outputName)));
		IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + outputName);

		vector<string> names;
		jKv(config, "d_PCLFrameVectorIn", names);
		IF_Le_F(names.empty(), "d_PCLFrameVectorIn must contain at least one input");
		m_vpPCLin.clear();
		for (const string &name : names)
		{
			d_PCLFrame *pFramein =
			    dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(name)));
			IF_Le_F(!pFramein, "d_PCLFrameVectorIn input not found: " + name);
			IF_Le_F(pFramein == m_pPCLout, "Merge input must differ from d_PCLFrameOut");
			m_vpPCLin.push_back(pFramein);
		}
		m_vInputStamps.assign(m_vpPCLin.size(), 0);
		m_vInputPoints.resize(m_vpPCLin.size());

		return true;
	}

	bool w_PCMerge::start(void)
	{
		NULL_F(m_pT);
		return m_pT->startThread(getUpdate, this);
	}

	bool w_PCMerge::check(void)
	{
		return m_pPCLout && w_ModuleBase::check();
	}

	void w_PCMerge::clear(void)
	{
		if (m_pPCLout)
		{
			m_pPCLout->set({});
		}
	}

	void w_PCMerge::updateMerge(void)
	{
		IF_(!check());

		bool changed = false;
		size_t count = 0;
		uint64_t stamp = 0;
		for (size_t i = 0; i < m_vpPCLin.size(); ++i)
		{
			if (m_vpPCLin[i]->getTstamp() != m_vInputStamps[i])
			{
				const uint64_t inputStamp = m_vpPCLin[i]->get(m_vInputPoints[i], 0);
				changed = changed || inputStamp != m_vInputStamps[i];
				m_vInputStamps[i] = inputStamp;
			}
			count += m_vInputPoints[i].size();
			stamp = std::max(stamp, m_vInputStamps[i]);
		}
		if (!changed)
		{
			return;
		}

		vector<GEOMETRY_POINT> points;
		points.reserve(count);
		std::unordered_map<MergeVoxel, size_t, MergeVoxelHash> voxels;
		vector<size_t> voxelCounts;
		const Isometry3f pose = m_pTf ? m_pTf->getPoseCombinedf() : Isometry3f::Identity();
		for (const vector<GEOMETRY_POINT> &input : m_vInputPoints)
		{
			for (const GEOMETRY_POINT &point : input)
			{
				GEOMETRY_POINT transformed = point;
				transformed.m_vP = pose * point.m_vP;
				if (m_rVoxel == 0.0f)
				{
					points.push_back(transformed);
					continue;
				}

				MergeVoxel voxel;
				if (!voxel.set(transformed.m_vP, m_rVoxel))
				{
					continue;
				}
				const auto inserted = voxels.emplace(voxel, points.size());
				if (inserted.second)
				{
					points.push_back(transformed);
					voxelCounts.push_back(1);
					continue;
				}

				const size_t index = inserted.first->second;
				GEOMETRY_POINT &merged = points[index];
				const float weight = 1.0f / static_cast<float>(++voxelCounts[index]);
				merged.m_vP += (transformed.m_vP - merged.m_vP) * weight;
				merged.m_vC += (transformed.m_vC - merged.m_vC) * weight;
				merged.m_tStamp = std::max(merged.m_tStamp, transformed.m_tStamp);
			}
		}

		// Keep the input clock domain. Equal merged timestamps are unchanged
		// to downstream timestamp consumers, including changes to older inputs.
		m_pPCLout->set(points, stamp);
	}

	void w_PCMerge::update(void)
	{
		while (m_pT->bRun())
		{
			m_pT->autoFPS();

			updateMerge();
		}
	}

}
