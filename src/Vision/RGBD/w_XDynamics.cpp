// w_XDynamics.cpp
// Created on: Jan 2, 2024
// Author: yankai

#include "w_XDynamics.h"

namespace kai
{

    w_XDynamics::w_XDynamics()
    {
        m_xdHDL.init();
        m_vSizeRGB = Vector2i(320, 240);
        m_vSizeD = Vector2i(320, 240);

        m_devURI = "192.168.31.3";
    }

    w_XDynamics::~w_XDynamics()
    {
        stop();
    }

    bool w_XDynamics::loadConfig(void)
    {
        IF_F(!w_RGBDBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "xdDevType", m_xdDevType);
        jKv(config, "xdProductType", m_xdProductType);
        jKv<int>(config, "vPhaseInt", m_xdCtrl.m_vPhaseInt);
        jKv<int>(config, "vSpaceInt", m_xdCtrl.m_vSpaceInt);
        jKv<int>(config, "vFreq", m_xdCtrl.m_vFreq);
        jKv(config, "binning", m_xdCtrl.m_binning);
        jKv(config, "phaseMode", m_xdCtrl.m_phaseMode);
        jKv(config, "mirrorMode", m_xdCtrl.m_mirrorMode);
        jKv(config, "algMode", m_xdCtrl.m_algMode);
        jKv(config, "rgbStride", m_xdCtrl.m_rgbStride);
        jKv(config, "rgbFmt", m_xdCtrl.m_rgbFmt);
        jKv(config, "bAE", m_xdCtrl.m_bAE);
        jKv(config, "preDist", m_xdCtrl.m_preDist);

        jKv(config, "dTdnMethod", m_xdCtrl.m_dTdnMethod);
        jKv(config, "dTdnLev", m_xdCtrl.m_dTdnLev);
        jKv(config, "dSdnMethod", m_xdCtrl.m_dSdnMethod);
        jKv(config, "dSdnLev", m_xdCtrl.m_dSdnLev);

        jKv(config, "gTdnMethod", m_xdCtrl.m_gTdnMethod);
        jKv(config, "gTdnLev", m_xdCtrl.m_gTdnLev);
        jKv(config, "gSdnMethod", m_xdCtrl.m_gSdnMethod);
        jKv(config, "gSdnLev", m_xdCtrl.m_gSdnLev);

        jKv(config, "dFlyPixLev", m_xdCtrl.m_dFlyPixLev);

        return true;
    }

    bool w_XDynamics::saveConfig(bool bExport)
    {
        IF_F(!w_RGBDBase::saveConfig(false));

        json &config = *m_pJ;
        config["xdDevType"] = m_xdDevType;
        config["xdProductType"] = m_xdProductType;
        config["vPhaseInt"] = {m_xdCtrl.m_vPhaseInt.x(), m_xdCtrl.m_vPhaseInt.y(),
                               m_xdCtrl.m_vPhaseInt.z(), m_xdCtrl.m_vPhaseInt.w()};
        config["vSpaceInt"] = {m_xdCtrl.m_vSpaceInt.x(), m_xdCtrl.m_vSpaceInt.y(),
                               m_xdCtrl.m_vSpaceInt.z(), m_xdCtrl.m_vSpaceInt.w()};
        config["vFreq"] = {m_xdCtrl.m_vFreq.x(), m_xdCtrl.m_vFreq.y()};
        config["binning"] = m_xdCtrl.m_binning;
        config["phaseMode"] = m_xdCtrl.m_phaseMode;
        config["mirrorMode"] = m_xdCtrl.m_mirrorMode;
        config["algMode"] = m_xdCtrl.m_algMode;
        config["rgbStride"] = m_xdCtrl.m_rgbStride;
        config["rgbFmt"] = m_xdCtrl.m_rgbFmt;
        config["bAE"] = m_xdCtrl.m_bAE;
        config["preDist"] = m_xdCtrl.m_preDist;
        config["dTdnMethod"] = m_xdCtrl.m_dTdnMethod;
        config["dTdnLev"] = m_xdCtrl.m_dTdnLev;
        config["dSdnMethod"] = m_xdCtrl.m_dSdnMethod;
        config["dSdnLev"] = m_xdCtrl.m_dSdnLev;
        config["gTdnMethod"] = m_xdCtrl.m_gTdnMethod;
        config["gTdnLev"] = m_xdCtrl.m_gTdnLev;
        config["gSdnMethod"] = m_xdCtrl.m_gSdnMethod;
        config["gSdnLev"] = m_xdCtrl.m_gSdnLev;
        config["dFlyPixLev"] = m_xdCtrl.m_dFlyPixLev;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_XDynamics::link(InstanceMgr *pM)
    {
        IF_F(!this->w_RGBDBase::link(pM));

        return true;
    }

    bool w_XDynamics::check(void)
    {
        NULL_F(m_pT);

        return w_RGBDBase::check();
    }

    bool w_XDynamics::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    void w_XDynamics::stop(void)
    {
        if (m_pT)
        {
            m_pT->join();
        }
        close();
    }

    void w_XDynamics::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);

        w_Console *pC = static_cast<w_Console *>(pConsole);
        // pC->addMsg("nState: " + i2str(m_vStates.size()), 0);
    }

    bool w_XDynamics::open(void)
    {
        OPENKAI_RETURN_IF(m_bOpened, true);
        int res = XD_SUCCESS;

        m_xdHDL.init();

        // init context
        XdynContextInit();

        XDYN_Streamer *pStream = CreateStreamerNet(
            static_cast<XDYN_PRODUCT_TYPE_e>(m_xdProductType), sCbEvent, this, m_devURI);
        if (pStream == nullptr)
        {
            LOG_E("CreateStreamerNet failed");
            return false;
        }

        res = pStream->OpenCamera(static_cast<XDYN_DEV_TYPE_e>(m_xdDevType));
        if (res != XD_SUCCESS)
        {
            LOG_E("OpenCamera failed: " + i2str(res));
            return false;
        }

        MemSinkCfg memCfg;
        memCfg.isUsed[MEM_AGENT_SINK_DEPTH] = m_bDepth;
        memCfg.isUsed[MEM_AGENT_SINK_CONFID] = m_bConfidence;
        memCfg.isUsed[MEM_AGENT_SINK_RGB] = m_bRGB;
        res = pStream->ConfigSinkType(XDYN_SINK_TYPE_CB, memCfg, sCbStream, this);
        if (res != XD_SUCCESS)
        {
            LOG_E("ConfigSinkType failed: " + i2str(res));
            return false;
        }

        res = pStream->ConfigAlgMode(static_cast<XDYN_ALG_MODE_E>(m_xdCtrl.m_algMode));
        if (res != XD_SUCCESS)
        {
            LOG_E("ConfigAlgMode failed: " + i2str(res));
            return false;
        }

        // config Depth
        unsigned int phaseInt[4] = {m_xdCtrl.m_vPhaseInt.x(),
                                    m_xdCtrl.m_vPhaseInt.y(),
                                    m_xdCtrl.m_vPhaseInt.z(),
                                    m_xdCtrl.m_vPhaseInt.w()};

        unsigned int spaceInt[4] = {m_xdCtrl.m_vSpaceInt.x(),
                                    m_xdCtrl.m_vSpaceInt.y(),
                                    m_xdCtrl.m_vSpaceInt.z(),
                                    m_xdCtrl.m_vSpaceInt.w()};

        // pStream->SetWorkMode();
        pStream->SetFps(m_devFPSD);
        pStream->SetCamInt(phaseInt, spaceInt);
        pStream->SetCamFreq(m_xdCtrl.m_vFreq.x(), m_xdCtrl.m_vFreq.y());
        pStream->SetCamBinning(static_cast<XDYN_BINNING_MODE_e>(
            m_xdCtrl.m_binning)); // 使用binning 2x2的方法，分辨率为320 * 240
        pStream->SetPhaseMode(static_cast<XDYN_PHASE_MODE_e>(m_xdCtrl.m_phaseMode));
        pStream->SetCamMirror(static_cast<XDYN_MIRROR_MODE_e>(m_xdCtrl.m_mirrorMode));
        res = pStream->ConfigCamParams();
        if (res != XD_SUCCESS)
        {
            LOG_E("conifg cam params failed: " + i2str(res));
            return false;
        }

        XdynCamInfo_t camInfo;
        pStream->GetCamInfo(&m_xdCamInfo);

        // config RGB
        XdynRes_t rgbRes;
        rgbRes.width = m_vSizeRGB.x();
        rgbRes.height = m_vSizeRGB.y();
        rgbRes.stride = m_xdCtrl.m_rgbStride;
        rgbRes.fmt = m_xdCtrl.m_rgbFmt;
        rgbRes.fps = m_devFPS;
        pStream->RgbSetRes(rgbRes);
        res = pStream->CfgRgbParams();
        if (res != XD_SUCCESS)
        {
            LOG_E("config rgb failed: " + i2str(res));
            return false;
        }

        MemSinkInfo sinkInfo;
        pStream->GetResolution(sinkInfo);

        // post processes

        // correction params
        pStream->Corr_SetAE(m_xdCtrl.m_bAE);
        pStream->Corr_SetPreDist(m_xdCtrl.m_preDist);
        res = pStream->ConfigCorrParam();
        if (res != XD_SUCCESS)
        {
            LOG_E("config corr param failed: " + i2str(res));
            return false;
        }

        // denoise
        pStream->PP_SetDepthDenoise(static_cast<XDYN_PP_TDENOISE_METHOD>(m_xdCtrl.m_dTdnMethod),
                                    static_cast<XDYN_PP_DENOISE_LEVEL>(m_xdCtrl.m_dTdnLev),
                                    static_cast<XDYN_PP_SDENOISE_METHOD>(m_xdCtrl.m_dSdnMethod),
                                    static_cast<XDYN_PP_DENOISE_LEVEL>(m_xdCtrl.m_dSdnLev));
        pStream->PP_SetGrayDenoise(static_cast<XDYN_PP_TDENOISE_METHOD>(m_xdCtrl.m_dTdnMethod),
                                   static_cast<XDYN_PP_DENOISE_LEVEL>(m_xdCtrl.m_dTdnLev),
                                   static_cast<XDYN_PP_SDENOISE_METHOD>(m_xdCtrl.m_dSdnMethod),
                                   static_cast<XDYN_PP_DENOISE_LEVEL>(m_xdCtrl.m_dSdnLev));
        pStream->PP_SetDeFlyPixel(m_xdCtrl.m_dFlyPixLev);
        pStream->ConfigPPParam();
        if (res != XD_SUCCESS)
        {
            LOG_E("config PP param failed: " + i2str(res));
            return false;
        }

        // init RGBD HDL interface
        XdynLensParams_t lensParams;
        pStream->GetRgbLensParams(lensParams);

        XdynRegParams_t regParams;
        pStream->GetCaliRegParams(regParams);

        const bool bInitialized =
            initHDL(&regParams, m_vSizeD.x(), m_vSizeD.y(), m_vSizeRGB.x(), m_vSizeRGB.y());
        if (!bInitialized)
        {
            LOG_E("initHDL failed");
            return false;
        }

        // start streaming
        res = pStream->StartStreaming();
        if (res != XD_SUCCESS)
        {
            LOG_E("start streaming failed: " + i2str(res));
            return false;
        }

        m_pXDStream = pStream;
        m_bOpened = true;
        return true;
    }

    void w_XDynamics::close(void)
    {
        if (m_pXDStream)
        {
            m_pXDStream->StopStreaming();
            m_pXDStream->CloseCamera();
            DestroyStreamer(m_pXDStream);
            m_pXDStream = nullptr;
            releaseHDL();
            XdynContextUninit();
        }
        w_RGBDBase::close();
    }

    void w_XDynamics::cbStream(MemSinkCfg *pCfg, XdynFrame_t *pData)
    {
        IF_(!check() || !pCfg || !pData);
        const uint64_t tStamp = getTns();
        Mat mDepth;
        Mat mRGB;
        XdynFrame_t *pD = nullptr;
        XdynFrame_t *pRGB = nullptr;
        XdynFrame_t *pConf = nullptr;

        if (pCfg->isUsed[MEM_AGENT_SINK_DEPTH])
        {
            pD = &pData[MEM_AGENT_SINK_DEPTH];
            if (pD->addr && pD->ex && pD->size >= m_vSizeD.prod() * sizeof(uint16_t))
            {
                auto *pDepthInfo = static_cast<XdynDepthFrameInfo_t *>(pD->ex);
                m_dScale = pDepthInfo->fUnitOfDepth * 0.001f;
                Mat mRaw(m_vSizeD.y(), m_vSizeD.x(), CV_16UC1, pD->addr);
                mRaw.convertTo(mDepth, CV_32FC1, m_dScale, m_dOfs);
                if (m_pDout)
                {
                    m_pDout->set(mDepth, tStamp);
                }
            }
        }

        if (pCfg->isUsed[MEM_AGENT_SINK_RGB])
        {
            pRGB = &pData[MEM_AGENT_SINK_RGB];
            if (pRGB->addr && pRGB->size >= m_vSizeRGB.prod() * 3 / 2)
            {
                Mat mYuv(m_vSizeRGB.y() * 3 / 2, m_vSizeRGB.x(), CV_8UC1, pRGB->addr);
                cv::cvtColor(mYuv, mRGB, COLOR_YUV2BGR_NV12);
                if (m_pRGBout)
                {
                    m_pRGBout->set(mRGB, tStamp);
                }
            }
        }

        if (m_pRGBDout && !mRGB.empty() && !mDepth.empty())
        {
            m_pRGBDout->set(mRGB, mDepth, tStamp);
        }
        if (pCfg->isUsed[MEM_AGENT_SINK_CONFID])
        {
            pConf = &pData[MEM_AGENT_SINK_CONFID];
        }
        if (m_pPCLout && (m_bPCL || m_bPCLRGB) && m_xdHDL.m_bInit &&
            !mDepth.empty() && !mRGB.empty() && pConf && pConf->addr)
        {
            runHDL(reinterpret_cast<unsigned short *>(pD->addr),
                   reinterpret_cast<unsigned char *>(pRGB->addr),
                   reinterpret_cast<unsigned char *>(pConf->addr));
        }
    }

    void w_XDynamics::runHDL(unsigned short *pD,
                             unsigned char *pRGB,
                             unsigned char *pConf)
    {
        m_xdHDL.m_in.pusDepth = pD;
        m_xdHDL.m_in.pucYuvImg = pRGB;
        m_xdHDL.m_in.pucConfidence = pConf;

        unsigned int puiSuccFlag = 0;
        unsigned int puiAbnormalFlag = 0;

        sitrpRunRGBProcess(m_xdHDL.m_pHDL, &m_xdHDL.m_in, &m_xdHDL.m_out, &puiSuccFlag,
                           &puiAbnormalFlag, FALSE);
        IF_(puiSuccFlag != RP_ARITH_SUCCESS);

        LOG_I("nP:" + i2str(m_xdHDL.m_out.uiOutRGBDLen));

        vector<GEOMETRY_POINT> vPCL;
        vPCL.reserve(m_xdHDL.m_out.uiOutRGBDLen);
        const uint64_t tStamp = getTns();
        for (unsigned int i = 0; i < m_xdHDL.m_out.uiOutRGBDLen; i++)
        {
            const RGBD_POINT_CLOUD &cloud = m_xdHDL.m_out.pstrRGBD[i];
            const Vector3f vP = Vector3f(cloud.fX, cloud.fY, cloud.fZ) * 0.001f;
            if (!vP.allFinite() || vP.z() <= 0)
            {
                continue;
            }
            const Vector3f vC = Vector3f(cloud.r, cloud.g, cloud.b) / 255.0f;
            vPCL.push_back({vP, vC, tStamp});
        }
        transformPCL(vPCL);
        m_pPCLout->set(vPCL, tStamp);
    }

    bool w_XDynamics::initHDL(XdynRegParams_t *regParams, uint16_t tofW, uint16_t tofH,
                              uint16_t rgbW, uint16_t rgbH)
    {
        releaseHDL();

        uint32_t puiInitSuccFlag = RP_INIT_SUCCESS;

        char cDllVerion[RP_ARITH_VERSION_LEN_MAX] = {0}; // algorithm version string
        sitrpGetVersion(cDllVerion);
        LOG_I("Get rgbd hdl version: " + string(cDllVerion));

        sitrpSetTofIntrinsicMat(m_xdHDL.m_rp.fTofIntrinsicMatrix, regParams->fTofIntrinsicMatrix,
                                RP_INTRINSIC_MATRIX_LEN, &puiInitSuccFlag, FALSE);
        sitrpSetRgbIntrinsicMat(m_xdHDL.m_rp.fRgbIntrinsicMatrix, regParams->fRgbIntrinsicMatrix,
                                RP_INTRINSIC_MATRIX_LEN, &puiInitSuccFlag, FALSE);
        sitrpSetTranslationMat(m_xdHDL.m_rp.fTranslationMatrix, regParams->fTranslationMatrix,
                               RP_TRANSLATION_MATRIX_LEN, &puiInitSuccFlag, FALSE);
        sitrpSetRotationMat(m_xdHDL.m_rp.fRotationMatrix, regParams->fRotationMatrix,
                            RP_ROTATION_MATRIX_LEN, &puiInitSuccFlag, FALSE);
        sitrpSetRgbPos(&(m_xdHDL.m_rp.bIsRgbCameraLeft), regParams->bIsRgbCameraLeft,
                       &puiInitSuccFlag, FALSE);

        m_xdHDL.m_dyn.usInDepthWidth = tofW;
        m_xdHDL.m_dyn.usInDepthHeight = tofH;
        m_xdHDL.m_dyn.usInYuvWidth = rgbW;
        m_xdHDL.m_dyn.usInYuvHeight = rgbH;

        m_xdHDL.m_dyn.usOutR2DWidth = tofW;
        m_xdHDL.m_dyn.usOutR2DHeight = tofH;
        m_xdHDL.m_dyn.usOutD2RWidth = tofW;
        m_xdHDL.m_dyn.usOutD2RHeight = tofH;

        m_xdHDL.m_dyn.uiOutRGBDLen = 0;
        m_xdHDL.m_dyn.ucEnableOutR2D = 0;
        m_xdHDL.m_dyn.ucEnableOutD2R = 0;
        m_xdHDL.m_dyn.ucEnableRGBDPCL = 1;
        m_xdHDL.m_dyn.ucThConfidence = 25;

        m_xdHDL.m_pHDL = sitrpInit(&puiInitSuccFlag, &m_xdHDL.m_rp, &m_xdHDL.m_dyn, FALSE, FALSE);
        if (puiInitSuccFlag > RP_ARITH_SUCCESS)
        {
            LOG_E("Algorithm initialize fail, puiInitSuccFlag: " + i2str(puiInitSuccFlag));
            return false;
        }

        // init in out buffer
        m_xdHDL.m_in.pThisGlbBuffer = m_xdHDL.m_pHDL;

        m_xdHDL.m_in.pucYuvImg = nullptr;
        m_xdHDL.m_in.usYuvWidth = rgbW;
        m_xdHDL.m_in.usYuvHeight = rgbH;

        m_xdHDL.m_in.pusDepth = nullptr;
        m_xdHDL.m_in.usDepthWidth = tofW;
        m_xdHDL.m_in.usDepthHeight = tofH;

        m_xdHDL.m_in.pucConfidence = nullptr;
        m_xdHDL.m_in.usConfWidth = tofW;
        m_xdHDL.m_in.usConfHeight = tofH;

        m_xdHDL.m_out.ucEnableOutR2D = 0;
        m_xdHDL.m_out.ucEnableOutD2R = 0;
        m_xdHDL.m_out.pstrRGBD =
            static_cast<RGBD_POINT_CLOUD *>(malloc(tofW * tofH * sizeof(RGBD_POINT_CLOUD)));
        m_xdHDL.m_out.ucEnableRGBDPCL = 1;

        m_xdHDL.m_bInit = true;

        return true;
    }

    void w_XDynamics::releaseHDL(void)
    {
        m_xdHDL.release();
    }

    void w_XDynamics::update(void)
    {
        while (m_pT->bRun())
        {
            if (!m_bOpened)
            {
                if (!open())
                {
                    LOG_E("Cannot open");
                    m_pT->sleepT(kNsPerSec);
                    continue;
                }
            }

            m_pT->autoFPS();
        }
    }

}
