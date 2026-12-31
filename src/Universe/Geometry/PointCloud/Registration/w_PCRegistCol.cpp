/*
 * w_PCRegistCol.cpp
 *
 *  Created on: Sept 6, 2020
 *      Author: yankai
 */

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
        const json &j = *m_pJ;

        jKv(j, "rVoxel", m_rVoxel);
        jKv(j, "maxDistance", m_maxDistance);
        jKv(j, "rNormal", m_rNormal);
        jKv(j, "maxNNnormal", m_maxNNnormal);
        jKv(j, "rFitness", m_rFitness);
        jKv(j, "rRMSE", m_rRMSE);
        jKv(j, "maxIter", m_maxIter);
        jKv(j, "minFit", m_minFit);

        return true;
    }

    bool w_PCRegistCol::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        json &j = *m_pJ;
        j["rVoxel"] = m_rVoxel;
        j["maxDistance"] = m_maxDistance;
        j["rNormal"] = m_rNormal;
        j["maxNNnormal"] = m_maxNNnormal;
        j["rFitness"] = m_rFitness;
        j["rRMSE"] = m_rRMSE;
        j["maxIter"] = m_maxIter;
        j["minFit"] = m_minFit;

        IF__(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_PCRegistCol::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));

        string tfName;
        jKv(*m_pJ, "w_TransformRigid", tfName);
        m_pTf = dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(tfName)));
        IF_Le_F(!tfName.empty() && !m_pTf, "w_TransformRigid not found: " + tfName);

        const json &j = *m_pJ;

        string n = "";
        jKv(j, "d_PCLFrameOut", n);
        m_pPCLout = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
        IF_Le_F(!m_pPCLout, "d_PCLFrameOut not found: " + n);

        n = "";
        jKv(j, "d_PCLFrameIn", n);
        m_pPCLin = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
        IF_Le_F(!m_pPCLin, "d_PCLFrameIn not found: " + n);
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

    double w_PCRegistCol::updateRegistration(open3d::geometry::PointCloud *pSrc, open3d::geometry::PointCloud *pTgt, Eigen::Matrix4d *pTresult)
    {
        IF__(!check(), -1);
        NULL__(pSrc, -1);
        NULL__(pTgt, -1);
        IF__(pSrc->IsEmpty(), -1);
        IF__(pTgt->IsEmpty(), -1);

        if (pSrc->normals_.empty())
        {
            pSrc->EstimateNormals(open3d::geometry::KDTreeSearchParamHybrid(m_rNormal, m_maxNNnormal));
        }
        if (pTgt->normals_.empty())
        {
            pTgt->EstimateNormals(open3d::geometry::KDTreeSearchParamHybrid(m_rNormal, m_maxNNnormal));
        }

        m_RR = RegistrationColoredICP(
            *pSrc,
            *pTgt,
            m_maxDistance,
            m_RR.transformation_,
            TransformationEstimationForColoredICP(),
            ICPConvergenceCriteria(m_rFitness,
                                   m_rRMSE,
                                   m_maxIter));

        if (pTresult)
        {
            *pTresult = m_RR.transformation_;
        }

        return m_RR.fitness_;
    }

    void w_PCRegistCol::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
        ((w_Console *)pConsole)->addMsg("Fitness = " + f2str((float)m_RR.fitness_) + ", Inliner_rmse = " + f2str((float)m_RR.inlier_rmse_));
    }

}
#endif
