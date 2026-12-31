#include "w_ApDrive.h"

namespace kai
{

    w_ApDrive::w_ApDrive()
    {
    }

    w_ApDrive::~w_ApDrive()
    {
    }

    bool w_ApDrive::loadConfig(void)
    {
        IF_F(!this->w_AutopilotBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "nSpd", m_nSpd);
        jKv(config, "nDir", m_nDir);
        jKv(config, "nStr", m_nStr);
        jKv<float>(config, "vSpdRange", m_vSpdRange);
        jKv<float>(config, "vStrRange", m_vStrRange);

        return true;
    }

    bool w_ApDrive::saveConfig(bool bExport)
    {
        IF_F(!w_AutopilotBase::saveConfig(false));

        json &config = *m_pJ;
        config["nSpd"] = m_nSpd;
        config["nDir"] = m_nDir;
        config["nStr"] = m_nStr;
        config["vSpdRange"] = {m_vSpdRange[0], m_vSpdRange[1]};
        config["vStrRange"] = {m_vStrRange[0], m_vStrRange[1]};
        if (!m_vM.empty())
        {
            json &motors = config["motors"];
            if (!motors.is_object())
            {
                motors = json::object();
            }
            for (const DRIVE_MOTOR &motor : m_vM)
            {
                json &value = motors[motor.m_configKey];
                if (!value.is_object())
                {
                    value = json::object();
                }
                value["kSpd"] = motor.m_kSpd;
                value["kStr"] = motor.m_kStr;
                if (motor.m_pActuator)
                {
                    value["w_ActuatorBase"] = motor.m_pActuator->getName();
                }
            }
        }

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_ApDrive::link(InstanceMgr *pM)
    {
        IF_F(!this->w_AutopilotBase::link(pM));
        const json &config = *m_pJ;

        m_vM.clear();
        const json *pJM = jK(config, "motors");
        OPENKAI_RETURN_IF(!pJM || !pJM->is_object(), true);
        const json &jM = *pJM;

        for (auto it = jM.begin(); it != jM.end(); it++)
        {
            const json &jEntry = it.value();
            IF_CONT(!jEntry.is_object());

            DRIVE_MOTOR motor;
            motor.m_configKey = it.key();
            jKv(jEntry, "kSpd", motor.m_kSpd);
            jKv(jEntry, "kStr", motor.m_kStr);

            string instanceName = "";
            jKv(jEntry, "w_ActuatorBase", instanceName);
            motor.m_pActuator = static_cast<w_ActuatorBase *>(pM->findModule(instanceName));

            m_vM.push_back(motor);
        }

        return true;
    }

    bool w_ApDrive::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_ApDrive::check(void)
    {
        return this->w_AutopilotBase::check();
    }

    void w_ApDrive::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_AutopilotBase::console(pConsole);

        w_Console *pC = static_cast<w_Console *>(pConsole);
        pC->addMsg("nSpd = " + f2str(m_nSpd) + ", nDir = " + f2str(m_nDir) +
                   ", nStr = " + f2str(m_nStr));
        for (size_t i = 0; i < m_vM.size(); i++)
        {
            DRIVE_MOTOR *pM = &m_vM[i];
            pC->addMsg("iMotor" + i2str(static_cast<int>(i)) + ": spd=" + f2str(pM->m_spd));
        }
    }

    void w_ApDrive::setSpeed(float nSpd)
    {
        m_nSpd = std::clamp(nSpd, m_vSpdRange.x(), m_vSpdRange.y());
    }

    void w_ApDrive::setDirection(float nDir)
    {
        m_nDir = nDir;
    }

    void w_ApDrive::setSteering(float nStr)
    {
        m_nStr = std::clamp(nStr, m_vStrRange.x(), m_vStrRange.y());
    }

    float w_ApDrive::getSpeed(void)
    {
        return m_nSpd;
    }

    float w_ApDrive::getDirection(void)
    {
        return m_nDir;
    }

    float w_ApDrive::getSteering(void)
    {
        return m_nStr;
    }

    float w_ApDrive::getMotorSpeed(int iM)
    {
        OPENKAI_RETURN_IF(iM < 0 || static_cast<size_t>(iM) >= m_vM.size(), 0.0);

        return m_vM[iM].m_spd;
    }

    void w_ApDrive::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            if (m_nSpd < 0.0)
            {
                m_nStr *= -1.0;
            }

            for (DRIVE_MOTOR &m : m_vM)
            {
                m.update(m_nSpd * m_nDir, m_nStr);
            }
        }
    }

}
