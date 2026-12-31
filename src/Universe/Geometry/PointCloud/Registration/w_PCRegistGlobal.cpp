// w_PCRegistGlobal.cpp
// Created on: Sept 6, 2020
// Author: yankai

#ifdef USE_OPEN3D
#include "w_PCRegistGlobal.h"
#include "PCLFrameToOpen3D.h"

namespace kai
{

    w_PCRegistGlobal::w_PCRegistGlobal()
    {
    }

    w_PCRegistGlobal::~w_PCRegistGlobal()
    {
    }

    bool w_PCRegistGlobal::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());
        const json &j = *m_pJ;

        jKv(j, "rNormal", m_rNormal);
        jKv(j, "rFeature", m_rFeature);
        jKv(j, "maxNNnormal", m_maxNNnormal);
        jKv(j, "maxNNfpfh", m_maxNNfpfh);

        return true;
    }

    bool w_PCRegistGlobal::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        json &j = *m_pJ;
        j["rNormal"] = m_rNormal;
        j["rFeature"] = m_rFeature;
        j["maxNNnormal"] = m_maxNNnormal;
        j["maxNNfpfh"] = m_maxNNfpfh;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_PCRegistGlobal::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));
        const json &j = *m_pJ;

        string n;

        n = "";
        jKv(j, "d_PCLFrameSourceIn", n);
        m_pSrcin = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
        IF_Le_F(!m_pSrcin, "d_PCLFrameSourceIn not found: " + n);

        n = "";
        jKv(j, "d_PCLFrameTargetIn", n);
        m_pTgtin = dynamic_cast<d_PCLFrame *>(static_cast<d_DataObjBase *>(pM->findDataObject(n)));
        IF_Le_F(!m_pTgtin, "d_PCLFrameTargetIn not found: " + n);

        n = "";
        jKv(j, "_PCtransform", n);
        m_pTf = static_cast<_PCtransform *>(pM->findModule(n));
        IF_Le_F(!m_pTf, "_PCtransform not found: " + n);

        return true;
    }

    bool w_PCRegistGlobal::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_PCRegistGlobal::check(void)
    {
        NULL_F(m_pSrcin);
        NULL_F(m_pTgtin);
        NULL_F(m_pTf);

        return w_ModuleBase::check();
    }

    void w_PCRegistGlobal::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            updateRegistration();
        }
    }

    void w_PCRegistGlobal::updateRegistration(void)
    {
        IF_(!check());

        open3d::geometry::PointCloud pcSrc = pclFrameToOpen3D(*m_pSrcin);
        open3d::geometry::PointCloud pcTgt = pclFrameToOpen3D(*m_pTgtin);

        IF_(pcSrc.IsEmpty());
        IF_(pcTgt.IsEmpty());

        Feature spFpfhSrc = *preprocess(pcSrc);
        Feature spFpfhTgt = *preprocess(pcTgt);

        // m_rr = FastGlobalRegistration(
        //     pcSrc,
        //     pcTgt,
        //     spFpfhSrc,
        //     spFpfhTgt,
        //     FastGlobalRegistrationOption());

        // IF_(m_rr.fitness_ < m_lastFit);
        // m_lastFit = m_rr.fitness_;

        // m_pTf->setTranslationMatrix(m_rr.transformation_);
    }

    std::shared_ptr<Feature> w_PCRegistGlobal::preprocess(open3d::geometry::PointCloud &pc)
    {
        pc.EstimateNormals(open3d::geometry::KDTreeSearchParamHybrid(m_rNormal, m_maxNNnormal));
        return ComputeFPFHFeature(
            pc,
            open3d::geometry::KDTreeSearchParamHybrid(m_rFeature, m_maxNNfpfh));
    }

    void w_PCRegistGlobal::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
        (static_cast<w_Console *>(pConsole))
            ->addMsg("Fitness = " + f2str(static_cast<float>(m_rr.fitness_)) +
                     ", Inliner_rmse = " + f2str(static_cast<float>(m_rr.inlier_rmse_)));
    }

}
#endif
