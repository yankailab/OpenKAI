// w_RGBDBase.cpp
// Created on: Jan 2, 2024
// Author: yankai

#include "w_RGBDBase.h"

namespace kai
{

	w_RGBDBase::w_RGBDBase()
	{
	}

	w_RGBDBase::~w_RGBDBase()
	{
		DEL(m_pTpp);
	}

	bool w_RGBDBase::loadConfig(void)
	{
		IF_F(!w_RGBBase::loadConfig());
		const json &j = *m_pJ;

		jKv(j, "devFPSD", m_devFPSD);
		jKv<int>(j, "vSizeD", m_vSizeD);
		jKv<float>(j, "vRangeD", m_vRangeD);
		jKv(j, "dScale", m_dScale);
		jKv(j, "dOfs", m_dOfs);

		jKv(j, "bDepth", m_bDepth);
		jKv(j, "bIR", m_bIR);
		jKv(j, "btRGB", m_btRGB);
		jKv(j, "btDepth", m_btDepth);
		jKv(j, "bConfidence", m_bConfidence);
		jKv(j, "fConfidenceThr", m_fConfidenceThr);

		jKv(j, "bIMU", m_bIMU);
		jKv(j, "bPCL", m_bPCL);
		jKv(j, "bPCLRGB", m_bPCLRGB);

		return true;
	}

	bool w_RGBDBase::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &j = *m_pJ;
		j["devFPSD"] = m_devFPSD;
		j["vSizeD"] = {m_vSizeD.x(), m_vSizeD.y()};
		j["vRangeD"] = {m_vRangeD.x(), m_vRangeD.y()};
		j["dScale"] = m_dScale;
		j["dOfs"] = m_dOfs;
		j["bDepth"] = m_bDepth;
		j["bIR"] = m_bIR;
		j["btRGB"] = m_btRGB;
		j["btDepth"] = m_btDepth;
		j["bConfidence"] = m_bConfidence;
		j["fConfidenceThr"] = m_fConfidenceThr;
		j["bIMU"] = m_bIMU;
		j["bPCL"] = m_bPCL;
		j["bPCLRGB"] = m_bPCLRGB;

		IF_F(m_pTpp && !m_pTpp->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_RGBDBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &j = *m_pJ;

		string n;

		jKv(j, "w_TransformRigid", n);
		m_pTf = dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(n)));
		IF_Le_F(!n.empty() && !m_pTf, "w_TransformRigid not found: " + n);

		n = "";
		jKv(j, "d_RGBDFrameOut", n);
		m_pRGBDout =
		    dynamic_cast<d_RGBDFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pRGBDout, "d_RGBDFrameOut not found: " + n);

		n = "";
		jKv(j, "d_RGBDFrameAlignedToRGBOut", n);
		m_pRGBDToRGBout =
		    dynamic_cast<d_RGBDFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pRGBDToRGBout, "d_RGBDFrameAlignedToRGBOut not found: " + n);

		n = "";
		jKv(j, "d_RGBDFrameAlignedToDepthOut", n);
		m_pRGBDToDepthout =
		    dynamic_cast<d_RGBDFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pRGBDToDepthout, "d_RGBDFrameAlignedToDepthOut not found: " + n);

		n = "";
		jKv(j, "d_RGBFrameDepthOut", n);
		m_pDout = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pDout, "d_RGBFrameDepthOut not found: " + n);

		n = "";
		jKv(j, "d_RGBFrameIROut", n);
		m_pIRout = dynamic_cast<d_RGBFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pIRout, "d_RGBFrameIROut not found: " + n);

		n = "";
		jKv(j, "d_PCLFrameOut", n);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pPCLout, "d_PCLFrameOut not found: " + n);

		n = "";
		jKv(j, "d_IMUStreamOut", n);
		m_pIMUout =
		    dynamic_cast<d_IMUStream *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
		IF_Le_F(!n.empty() && !m_pIMUout, "d_IMUStreamOut not found: " + n);

		return true;
	}

	bool w_RGBDBase::check(void)
	{
		return w_RGBBase::check();
	}

	void w_RGBDBase::transformPCL(vector<GEOMETRY_POINT> &points)
	{
		NULL_(m_pTf);
		// Use one pose for the whole cloud, even while the transform is adjusted.
		const Isometry3f pose = m_pTf->getPoseCombinedf();
		float matrix[3][4];
		for (unsigned row = 0; row < 3; ++row)
		{
			for (unsigned col = 0; col < 4; ++col)
			{
				matrix[row][col] = pose(row, col);
			}
		}
		// Dense frames must reach consumers before their freshness deadline.
		// Avoid constructing an Eigen transform expression for every pixel,
		// which is expensive in unoptimized camera/debug builds.
		for (GEOMETRY_POINT &point : points)
		{
			float *position = point.m_vP.data();
			const float x = position[0];
			const float y = position[1];
			const float z = position[2];
			for (unsigned row = 0; row < 3; ++row)
			{
				position[row] = matrix[row][0] * x + matrix[row][1] * y +
					matrix[row][2] * z + matrix[row][3];
			}
		}
	}

	Vector2f w_RGBDBase::getDepthRange(void)
	{
		return m_vRangeD;
	}

	float w_RGBDBase::getDepthScale(void)
	{
		return m_dScale;
	}

	float w_RGBDBase::getDepthOffset(void)
	{
		return m_dOfs;
	}

	void w_RGBDBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_RGBBase::console(pConsole);

		NULL_(m_pTpp);
		m_pTpp->console(pConsole);
	}

}
