// w_TransformRigid.h
// Created on: May 24, 2020
// Author: yankai

#ifndef OPENKAI_UNIVERSE_W_TRANSFORM_RIGID_H
#define OPENKAI_UNIVERSE_W_TRANSFORM_RIGID_H

#include "../Base/w_ModuleBase.h"
#include "../Utility/util.h"
#include "../Utility/utilTime.h"
#include "../UI/w_Console.h"

#include <mutex>
#include <vector>

namespace kai
{

    // Rigid transforms form a kinematic tree linked before worker threads start.

    class w_TransformRigid : public w_ModuleBase
    {
    public:
        w_TransformRigid();
        virtual ~w_TransformRigid() override;

        virtual bool loadConfig(void) override;
        virtual bool link(InstanceMgr *pM) override;
        virtual bool start(void) override;
        virtual bool check(void) override;
        virtual void console(void *pConsole) override;
        virtual void jsonCmd(const json &request, void *pJSONBase) override;

        virtual bool saveConfig(bool bExport) override;

        virtual void setTranslation(const Vector3d &vP);
        virtual void setTranslation(double x, double y, double z);
        virtual void setAngles(const Vector3d &vA);
        virtual void setAngles(double roll, double pitch, double yaw);
        virtual void setRotation(const Quaterniond &vOrt, bool bConvertToEulerAngles = false);
        virtual void setRotation(double x, double y, double z, double w,
                                 bool bConvertToEulerAngles = false);

        virtual Vector3d getTranslation(void);
        virtual void getTranslation(double &x, double &y, double &z);
        virtual Vector3d getAngles(void);
        virtual void getAngles(double &roll, double &pitch, double &yaw);
        virtual Quaterniond getRotation(void);
        virtual void getRotation(double &x, double &y, double &z, double &w);

        virtual Isometry3d getPose(void);
        virtual Isometry3f getPosef(void);
        virtual Isometry3d getPoseCombined(void);
        virtual Isometry3f getPoseCombinedf(void);

    protected:
        virtual void updatePose(void);
        virtual void updateEulerAngles(void);
        virtual void updatePoseCombined(void);
        virtual void updateChildNodes(void);

    private:
        bool attachParent(w_TransformRigid *pParent);
        virtual void update(void) override;

        static void *getUpdate(void *pInstance)
        {
            (static_cast<w_TransformRigid *>(pInstance))->update();
            return nullptr;
        }

    protected:
        // Getters return locked snapshots; callers never retain mutable worker state.
        std::recursive_mutex m_mtxPose;
        w_TransformRigid *m_pTfParent = nullptr; // kinematic tree parent node
        vector<w_TransformRigid *> m_vpTf;       // kinematic tree children nodes

        Vector3d m_vT = Vector3d::Zero();           // translation
        Quaterniond m_vR = Quaterniond::Identity(); // rotation
        Vector3d m_vAngle = Vector3d::Zero(); // euler angles (radian) in roll, pitch, yaw order

        // combined Translation/Rotation transform for this instance
        Isometry3d m_mPose = Isometry3d::Identity();
        Isometry3f m_mPosef = Isometry3f::Identity(); // casted from m_mPose for quick calc

        // combined transform from parent to this instance
        Isometry3d m_mPoseCombined = Isometry3d::Identity();
        // casted from m_mPoseCombined for quick calc
        Isometry3f m_mPoseCombinedf = Isometry3f::Identity();
    };

}
#endif
