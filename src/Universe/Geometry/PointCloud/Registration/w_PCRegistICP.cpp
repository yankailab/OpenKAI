// w_PCRegistICP.cpp
// Created on: Sept 6, 2020
// Author: yankai

#ifdef USE_OPEN3D
#include "w_PCRegistICP.h"
#include "PCLFrameToOpen3D.h"

namespace kai
{

    w_PCRegistICP::w_PCRegistICP()
    {
    }

    w_PCRegistICP::~w_PCRegistICP()
    {
    }

    bool w_PCRegistICP::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "est", reinterpret_cast<int &>(m_est));
        jKv(config, "thr", m_thr);

        return true;
    }

    bool w_PCRegistICP::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        json &config = *m_pJ;
        config["est"] = static_cast<int>(m_est);
        config["thr"] = m_thr;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_PCRegistICP::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));
        const json &config = *m_pJ;

        string instanceName;

        instanceName = "";
        jKv(config, "d_PCLFrameSourceIn", instanceName);
        m_pSrcin = dynamic_cast<d_PCLFrame *>(
            static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
        IF_Le_F(!m_pSrcin, instanceName + ": not found");

        instanceName = "";
        jKv(config, "d_PCLFrameTargetIn", instanceName);
        m_pTgtin = dynamic_cast<d_PCLFrame *>(
            static_cast<d_DataObjBase *>(pM->findDataObject(instanceName)));
        IF_Le_F(!m_pTgtin, instanceName + ": not found");

        instanceName = "";
        jKv(config, "_PCtransform", instanceName);
        m_pTf = static_cast<_PCtransform *>(pM->findModule(instanceName));
        IF_Le_F(!m_pTf, instanceName + ": not found");

        return true;
    }

    bool w_PCRegistICP::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_PCRegistICP::check(void)
    {
        NULL_F(m_pSrcin);
        NULL_F(m_pTgtin);
        NULL_F(m_pTf);

        return w_ModuleBase::check();
    }

    void w_PCRegistICP::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
        (static_cast<w_Console *>(pConsole))
            ->addMsg("Fitness = " + f2str(static_cast<float>(m_rr.fitness_)) +
                     ", Inliner_rmse = " + f2str(static_cast<float>(m_rr.inlier_rmse_)));
    }

    void w_PCRegistICP::updateRegistration(void)
    {
        IF_(!check());

        open3d::geometry::PointCloud pcSrc = pclFrameToOpen3D(*m_pSrcin);
        open3d::geometry::PointCloud pcTgt = pclFrameToOpen3D(*m_pTgtin);

        IF_(pcSrc.IsEmpty());
        IF_(pcTgt.IsEmpty());

        if (m_est == icp_p2point)
        {
            m_rr = RegistrationICP(
                pcSrc,
                pcTgt,
                m_thr,
                //                Eigen::Matrix4d::Identity(),
                                   m_rr.transformation_,
                TransformationEstimationPointToPoint());
        }
        else if (m_est == icp_p2plane)
        {
            pcTgt.EstimateNormals();
            m_rr = RegistrationICP(
                pcSrc,
                pcTgt,
                m_thr,
                //                Eigen::Matrix4d::Identity(),
                                   m_rr.transformation_,
                TransformationEstimationPointToPlane());
        }
        else
        {
            return;
        }

        IF_(m_rr.fitness_ < m_lastFit);
        m_lastFit = m_rr.fitness_;

        m_pTf->setTranslationMatrix(m_rr.transformation_);
    }

    void w_PCRegistICP::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            updateRegistration();
        }
    }

}
#endif
