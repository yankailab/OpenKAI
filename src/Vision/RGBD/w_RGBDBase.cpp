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
		const json &config = *m_pJ;

		jKv(config, "devFPSD", m_devFPSD);
		jKv<int>(config, "vSizeD", m_vSizeD);
		jKv<float>(config, "vRangeD", m_vRangeD);
		jKv(config, "dScale", m_dScale);
		jKv(config, "dOfs", m_dOfs);

		jKv(config, "bDepth", m_bDepth);
		jKv(config, "bIR", m_bIR);
		jKv(config, "btRGB", m_btRGB);
		jKv(config, "btDepth", m_btDepth);
		jKv(config, "bConfidence", m_bConfidence);
		jKv(config, "fConfidenceThr", m_fConfidenceThr);

		jKv(config, "bIMU", m_bIMU);
		jKv(config, "bPCL", m_bPCL);
		jKv(config, "bPCLRGB", m_bPCLRGB);

		return true;
	}

	bool w_RGBDBase::saveConfig(bool bExport)
	{
		IF_F(!w_RGBBase::saveConfig(false));

		json &config = *m_pJ;
		config["devFPSD"] = m_devFPSD;
		config["vSizeD"] = {m_vSizeD.x(), m_vSizeD.y()};
		config["vRangeD"] = {m_vRangeD.x(), m_vRangeD.y()};
		config["dScale"] = m_dScale;
		config["dOfs"] = m_dOfs;
		config["bDepth"] = m_bDepth;
		config["bIR"] = m_bIR;
		config["btRGB"] = m_btRGB;
		config["btDepth"] = m_btDepth;
		config["bConfidence"] = m_bConfidence;
		config["fConfidenceThr"] = m_fConfidenceThr;
		config["bIMU"] = m_bIMU;
		config["bPCL"] = m_bPCL;
		config["bPCLRGB"] = m_bPCLRGB;

		IF_F(m_pTpp && !m_pTpp->saveConfig(false));

		OPENKAI_RETURN_IF(!bExport, true);
		return m_pJcfg->saveToFile();
	}

	bool w_RGBDBase::link(InstanceMgr *pM)
	{
		IF_F(!this->w_RGBBase::link(pM));
		const json &config = *m_pJ;

		string instanceName;

		jKv(config, "w_TransformRigid", instanceName);
		m_pTf = dynamic_cast<w_TransformRigid *>(
		    static_cast<w_ModuleBase *>(pM->findModule(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pTf, "w_TransformRigid not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_RGBDFrameOut", instanceName);
		m_pRGBDout =
		    dynamic_cast<d_RGBDFrame *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pRGBDout, "d_RGBDFrameOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_RGBDFrameAlignedToRGBOut", instanceName);
		m_pRGBDToRGBout =
		    dynamic_cast<d_RGBDFrame *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pRGBDToRGBout,
		        "d_RGBDFrameAlignedToRGBOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_RGBDFrameAlignedToDepthOut", instanceName);
		m_pRGBDToDepthout =
		    dynamic_cast<d_RGBDFrame *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pRGBDToDepthout,
		        "d_RGBDFrameAlignedToDepthOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_RGBFrameDepthOut", instanceName);
		m_pDout = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pDout, "d_RGBFrameDepthOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_RGBFrameIROut", instanceName);
		m_pIRout = dynamic_cast<d_RGBFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pIRout, "d_RGBFrameIROut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_PCLFrameOut", instanceName);
		m_pPCLout = dynamic_cast<d_PCLFrame *>(
		    static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pPCLout, "d_PCLFrameOut not found: " + instanceName);

		instanceName = "";
		jKv(config, "d_IMUStreamOut", instanceName);
		m_pIMUout =
		    dynamic_cast<d_IMUStream *>(
		        static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
		IF_Le_F(!instanceName.empty() && !m_pIMUout, "d_IMUStreamOut not found: " + instanceName);

		return true;
	}

	bool w_RGBDBase::check(void)
	{
		return w_RGBBase::check();
	}

	void w_RGBDBase::console(void *pConsole)
	{
		NULL_(pConsole);
		this->w_RGBBase::console(pConsole);

		NULL_(m_pTpp);
		m_pTpp->console(pConsole);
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

}
