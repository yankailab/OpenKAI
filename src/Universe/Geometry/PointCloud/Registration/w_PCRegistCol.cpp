// w_PCRegistCol.cpp
// Created on: Sept 6, 2020
// Author: yankai

#ifdef USE_OPEN3D
#include "w_PCRegistCol.h"

namespace kai
{

    w_PCRegistCol::w_PCRegistCol()
    {
    }

    w_PCRegistCol::~w_PCRegistCol()
    {
    }

    bool w_PCRegistCol::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "rVoxel", m_rVoxel);
        jKv(config, "maxDistance", m_maxDistance);
        jKv(config, "rNormal", m_rNormal);
        jKv(config, "maxNNNormal", m_maxNNNormal);
        jKv(config, "rFitness", m_rFitness);
        jKv(config, "rRMSE", m_rRMSE);
        jKv(config, "maxIter", m_maxIter);
        jKv(config, "minFit", m_minFit);

        return true;
    }

    bool w_PCRegistCol::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        json &config = *m_pJ;
        config["rVoxel"] = m_rVoxel;
        config["maxDistance"] = m_maxDistance;
        config["rNormal"] = m_rNormal;
        config["maxNNNormal"] = m_maxNNNormal;
        config["rFitness"] = m_rFitness;
        config["rRMSE"] = m_rRMSE;
        config["maxIter"] = m_maxIter;
        config["minFit"] = m_minFit;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_PCRegistCol::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));

        string tfName;
        jKv(*m_pJ, "w_TransformRigid", tfName);
        m_pTf =
            dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
        IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

        const json &config = *m_pJ;

        string instanceName = "";
        jKv(config, "d_PCLFrameOut", instanceName);
        m_pPCLout = dynamic_cast<d_PCLFrame *>(
            static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
        IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + instanceName);

        instanceName = "";
        jKv(config, "d_PCLFrameIn", instanceName);
        m_pPCLin = dynamic_cast<d_PCLFrame *>(
            static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
        IF_Le_F(!m_pPCLin, "d_PCLFrameIn not found: " + instanceName);
        IF_Le_F(m_pPCLin == m_pPCLout, "d_PCLFrameIn must differ from d_PCLFrameOut");

        return true;
    }

    bool w_PCRegistCol::start(void)
    {
        NULL_F(m_pT); // work in none thread mode

        return m_pT->startThread(getUpdate, this);
    }

    bool w_PCRegistCol::check(void)
    {
        return m_pPCLout && m_pPCLin && w_ModuleBase::check();
    }

    void w_PCRegistCol::clear(void)
    {
        if (m_pPCLout)
        {
            m_pPCLout->set({});
        }
    }

    void w_PCRegistCol::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
        (static_cast<w_Console *>(pConsole))
            ->addMsg("Fitness = " + f2str(static_cast<float>(m_rr.fitness_)) +
                     ", Inliner_rmse = " + f2str(static_cast<float>(m_rr.inlier_rmse_)));
    }

    void w_PCRegistCol::updatePC(void)
    {
        // TODO: publish the registered point cloud to m_pPCLout.
    }

    bool w_PCRegistCol::updateRegistration(void)
    {
        IF_F(!check());

        // TODO: register successive snapshots from m_pPCLin.
        return true;
    }

    double w_PCRegistCol::updateRegistration(open3d::geometry::PointCloud *pSrc,
                                             open3d::geometry::PointCloud *pTgt,
                                             Eigen::Matrix4d *pTresult)
    {
        OPENKAI_RETURN_IF(!check(), -1);
        OPENKAI_RETURN_IF_NULL(pSrc, -1);
        OPENKAI_RETURN_IF_NULL(pTgt, -1);
        OPENKAI_RETURN_IF(pSrc->IsEmpty(), -1);
        OPENKAI_RETURN_IF(pTgt->IsEmpty(), -1);

        if (pSrc->normals_.empty())
        {
            pSrc->EstimateNormals(
                open3d::geometry::KDTreeSearchParamHybrid(m_rNormal, m_maxNNNormal));
        }
        if (pTgt->normals_.empty())
        {
            pTgt->EstimateNormals(
                open3d::geometry::KDTreeSearchParamHybrid(m_rNormal, m_maxNNNormal));
        }

        m_rr = RegistrationColoredICP(
            *pSrc,
            *pTgt,
            m_maxDistance,
            m_rr.transformation_,
                                      TransformationEstimationForColoredICP(),
                                      ICPConvergenceCriteria(m_rFitness,
                                   m_rRMSE,
                                   m_maxIter));

        if (pTresult)
        {
            *pTresult = m_rr.transformation_;
        }

        return m_rr.fitness_;
    }

    void w_PCRegistCol::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            if (updateRegistration())
            {
                updatePC();
            }
        }
    }

}
#endif
