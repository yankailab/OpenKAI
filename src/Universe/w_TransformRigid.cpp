// w_TransformRigid.cpp
// Created on: May 24, 2020
// Author: yankai

#include "w_TransformRigid.h"
#include "../Protocol/w_JSONBase.h"

namespace kai
{

    w_TransformRigid::w_TransformRigid()
    {
    }

    w_TransformRigid::~w_TransformRigid()
    {
        if (m_pT)
        {
            m_pT->join();
        }
    }

    bool w_TransformRigid::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());
        const json &config = *m_pJ;

        jKv<double>(config, "vT", m_vT);
        jKv<double>(config, "vR", m_vR.coeffs());
        IF_Le_F(!m_vT.allFinite() || !m_vR.coeffs().allFinite() || m_vR.norm() <= 0.0 ||
                    !std::isfinite(m_vR.norm()), "Invalid rigid transform");
        setRotation(m_vR, true);

        return true;
    }

    bool w_TransformRigid::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));

        const json &config = *m_pJ;

        string nP;
        jKv(config, "w_TransformRigidParent", nP);
        w_TransformRigid *pParent =
            dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(nP)));
        IF_Le_F(!nP.empty() && !pParent, "w_TransformRigidParent not found: " + nP);
        if (pParent && !attachParent(pParent))
        {
            return false;
        }

        vector<string> vN;
        jKv(config, "w_TransformRigidChildren", vN);
        for (const string &n : vN)
        {
            w_TransformRigid *pTf =
                dynamic_cast<w_TransformRigid *>(static_cast<w_ModuleBase *>(pM->findModule(n)));
            IF_Le_F(!pTf, "w_TransformRigid child not found: " + n);
            IF_F(!pTf->attachParent(this));
        }

        updatePoseCombined();
        return true;
    }

    bool w_TransformRigid::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_TransformRigid::check(void)
    {
        return this->w_ModuleBase::check();
    }

    void w_TransformRigid::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);

        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        w_Console *pC = static_cast<w_Console *>(pConsole);
        pC->addMsg("vT = (" + f2str(m_vT.x()) + "," + f2str(m_vT.y()) + ", " + f2str(m_vT.z()) +
                   ")");
        pC->addMsg("vAngle(R,P,Y) = (" + f2str(m_vAngle.x()) + "," + f2str(m_vAngle.y()) + ", " +
                   f2str(m_vAngle.z()) + ")");
        pC->addMsg("vR = (" + f2str(m_vR.x()) + "," + f2str(m_vR.y()) + ", " + f2str(m_vR.z()) +
                   ", " + f2str(m_vR.w()) + ")");
    }

    void w_TransformRigid::jsonCmd(const json &request, void *pJSONBase)
    {
        auto *transport = static_cast<w_JSONBase *>(pJSONBase);
        if (!transport || !request.is_object() || !request.contains("cmd") ||
            !request["cmd"].is_string())
        {
            return;
        }
        const string cmd = request["cmd"].get<string>();
        if (cmd != "getConfig" && cmd != "setConfig" && cmd != "saveConfig")
        {
            return;
        }

        json reply = {{"cmd", cmd}, {"module", getName()}, {"bSuccess", true}};
        if (request.contains("requestId"))
        {
            reply["requestId"] = request["requestId"];
        }
        {
            std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
            try
            {
                if (cmd == "setConfig")
                {
                    const json config = request.value("config", json());
                    if (!config.is_object())
                    {
                        throw std::invalid_argument("Expected a config object");
                    }
                    Vector3d translation = m_vT;
                    Vector3d angles = m_vAngle;
                    for (const auto &field : config.items())
                    {
                        const string &key = field.key();
                        if (key != "vT" && key != "vAngle")
                        {
                            throw std::invalid_argument("Unknown transform setting: " + key);
                        }
                        const json &values = field.value();
                        if (!values.is_array() || values.size() != 3)
                        {
                            throw std::invalid_argument(key + " requires three finite numbers");
                        }
                        Vector3d &target = key == "vT" ? translation : angles;
                        for (size_t axis = 0; axis < 3; ++axis)
                        {
                            const json &value = values[axis];
                            if (value.is_number())
                            {
                                target[axis] = value.get<double>();
                            }
                            else if (value.is_string())
                            {
                                const string text = value.get<string>();
                                size_t consumed = 0;
                                target[axis] = std::stod(text, &consumed);
                                if (consumed != text.size())
                                {
                                    throw std::invalid_argument(
                                        key + " requires three finite numbers");
                                }
                            }
                            else
                            {
                                throw std::invalid_argument(key + " requires three finite numbers");
                            }
                            if (!std::isfinite(target[axis]))
                            {
                                throw std::invalid_argument(key + " requires three finite numbers");
                            }
                        }
                    }
                    // Validate the complete request before publishing one locked pose update.
                    if (config.contains("vAngle"))
                    {
                        m_vT = translation;
                        setAngles(angles);
                    }
                    else if (config.contains("vT"))
                    {
                        setTranslation(translation);
                    }
                }
                else if (cmd == "saveConfig")
                {
                    reply["bSuccess"] = saveConfig(true);
                    if (!reply["bSuccess"].get<bool>())
                    {
                        reply["error"] = "Could not save the launch configuration";
                    }
                }
            }
            catch (const std::exception &cause)
            {
                reply["bSuccess"] = false;
                reply["error"] = cause.what();
            }
            // Quaternion setters may have changed the pose since the last console request.
            updateEulerAngles();
            reply["config"] = {{"vT", {m_vT.x(), m_vT.y(), m_vT.z()}},
                               {"vR", {m_vR.x(), m_vR.y(), m_vR.z(), m_vR.w()}},
                               {"vAngle", {m_vAngle.x(), m_vAngle.y(), m_vAngle.z()}}};
        }
        transport->sendJson(reply);
    }

    bool w_TransformRigid::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        json &config = *m_pJ;
        config["vT"] = {m_vT.x(), m_vT.y(), m_vT.z()};
        config["vR"] = {m_vR.x(), m_vR.y(), m_vR.z(), m_vR.w()};

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    void w_TransformRigid::setTranslation(const Vector3d &vP)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        if (!vP.allFinite())
        {
            return;
        }
        m_vT = vP;
        updatePose();
    }

    void w_TransformRigid::setTranslation(double x, double y, double z)
    {
        setTranslation(Vector3d(x, y, z));
    }

    void w_TransformRigid::setAngles(const Vector3d &vA)
    {
        setAngles(vA.x(), vA.y(), vA.z());
    }

    void w_TransformRigid::setAngles(double roll, double pitch, double yaw)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        if (!Vector3d(roll, pitch, yaw).allFinite())
        {
            return;
        }
        m_vAngle = Vector3d(roll, pitch, yaw);
        setRotation(Eigen::AngleAxisd(yaw, Vector3d::UnitZ()) *
                    Eigen::AngleAxisd(pitch, Vector3d::UnitY()) *
                    Eigen::AngleAxisd(roll, Vector3d::UnitX()));
    }

    void w_TransformRigid::setRotation(const Quaterniond &vOrt, bool bConvertToEulerAngles)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        if (!vOrt.coeffs().allFinite() || vOrt.norm() <= 0.0 || !std::isfinite(vOrt.norm()))
        {
            return;
        }
        m_vR = vOrt.normalized();
        updatePose();

        IF_(!bConvertToEulerAngles);
        updateEulerAngles();
    }

    void w_TransformRigid::setRotation(double x, double y, double z, double w,
                                       bool bConvertToEulerAngles)
    {
        setRotation(Quaterniond(w, x, y, z), bConvertToEulerAngles);
    }

    Vector3d w_TransformRigid::getTranslation(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        return m_vT;
    }

    void w_TransformRigid::getTranslation(double &x, double &y, double &z)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        x = m_vT.x();
        y = m_vT.y();
        z = m_vT.z();
    }

    Vector3d w_TransformRigid::getAngles(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        return m_vAngle;
    }

    void w_TransformRigid::getAngles(double &roll, double &pitch, double &yaw)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        roll = m_vAngle.x();
        pitch = m_vAngle.y();
        yaw = m_vAngle.z();
    }

    Quaterniond w_TransformRigid::getRotation(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        return m_vR;
    }

    void w_TransformRigid::getRotation(double &x, double &y, double &z, double &w)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        x = m_vR.x();
        y = m_vR.y();
        z = m_vR.z();
        w = m_vR.w();
    }

    Isometry3d w_TransformRigid::getPose(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        return m_mPose;
    }

    Isometry3f w_TransformRigid::getPosef(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        return m_mPosef;
    }

    Isometry3d w_TransformRigid::getPoseCombined(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        updatePoseCombined();
        return m_mPoseCombined;
    }

    Isometry3f w_TransformRigid::getPoseCombinedf(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        updatePoseCombined();
        return m_mPoseCombinedf;
    }

    void w_TransformRigid::updatePose(void)
    {
        m_mPose.linear() = m_vR.toRotationMatrix();
        m_mPose.translation() = m_vT;
        m_mPosef = m_mPose.cast<float>();
        updatePoseCombined();
    }

    void w_TransformRigid::updateEulerAngles(void)
    {
        m_vAngle = m_vR.toRotationMatrix().canonicalEulerAngles(2, 1, 0).reverse();
    }

    void w_TransformRigid::updatePoseCombined(void)
    {
        std::lock_guard<std::recursive_mutex> lock(m_mtxPose);
        const Isometry3d pose = m_pTfParent ? m_pTfParent->getPoseCombined() * m_mPose : m_mPose;
        if ((pose.matrix().array() == m_mPoseCombined.matrix().array()).all())
        {
            return;
        }
        m_mPoseCombined = pose;
        m_mPoseCombinedf = pose.cast<float>();
        updateChildNodes();
    }

    void w_TransformRigid::updateChildNodes(void)
    {
        for (w_TransformRigid *pTf : m_vpTf)
        {
            pTf->catchUp();
        }
    }

    bool w_TransformRigid::attachParent(w_TransformRigid *pParent)
    {
        // A node may be named from either end of an edge, but has only one parent.
        IF_Le_F(m_pTfParent && m_pTfParent != pParent, "Conflicting rigid transform parents");
        for (w_TransformRigid *pTf = pParent; pTf; pTf = pTf->m_pTfParent)
        {
            IF_Le_F(pTf == this, "Cycle in rigid transform tree");
        }

        m_pTfParent = pParent;
        auto &children = pParent->m_vpTf;
        if (std::find(children.begin(), children.end(), this) == children.end())
        {
            children.push_back(this);
        }
        return true;
    }

    void w_TransformRigid::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            if (!m_pT->bRun())
            {
                break;
            }
            updatePoseCombined();
        }
    }

}
