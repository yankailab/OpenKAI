#ifndef OPENKAI_AUTOPILOT_GROUND_W_AP_DRIVE_H
#define OPENKAI_AUTOPILOT_GROUND_W_AP_DRIVE_H

#include "../w_AutopilotBase.h"
#include "../../Actuator/w_ActuatorBase.h"
#include "../../Base/macro.h"

#include <string>
#include <vector>

namespace kai
{
    struct DRIVE_MOTOR
    {
        string m_configKey;
        float m_kSpd = 1.0; // velocity +/-
        float m_kStr = 1.0;
        float m_spd = 0.0;
        ;
        w_ActuatorBase *m_pActuator = nullptr;

        void update(float nSpd, float nStr)
        {
            m_spd = nSpd * m_kSpd + nStr * m_kStr;

            NULL_(m_pActuator);
            m_pActuator->speed()->setTarget(m_spd);
        }
    };

    class w_ApDrive : public w_AutopilotBase
    {
    public:
        w_ApDrive();
        ~w_ApDrive() override;

        virtual bool loadConfig(void) override;
        bool saveConfig(bool bExport) override;
        virtual bool link(InstanceMgr *pM) override;
        virtual bool start(void) override;
        virtual bool check(void) override;
        virtual void console(void *pConsole) override;

        virtual void setSpeed(float nSpd);
        virtual void setDirection(float nDir);
        virtual void setSteering(float nStr);

        virtual float getSpeed(void);
        virtual float getDirection(void);
        virtual float getSteering(void);

        virtual float getMotorSpeed(int iM);

    private:
        virtual void update(void) override;

        static void *getUpdate(void *pInstance)
        {
            (static_cast<w_ApDrive *>(pInstance))->update();
            return nullptr;
        }

    protected:
        float m_nSpd = 0.0;
        float m_nDir = 1.0;
        float m_nStr = 0.0;

        Vector2f m_vSpdRange = Vector2f(-1.0, 1.0);
        Vector2f m_vStrRange = Vector2f(-1.0, 1.0);

        vector<DRIVE_MOTOR> m_vM;
    };

}
#endif
