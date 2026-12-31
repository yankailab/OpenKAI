/*
 * w_PCDownSample.h
 *
 *  Created on: Feb 7, 2021
 *      Author: yankai
 */

#ifndef OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_DOWN_SAMPLE_H
#define OPENKAI_UNIVERSE_GEOMETRY_POINT_CLOUD_PIPELINE_W_PC_DOWN_SAMPLE_H

#include "../../../w_TransformRigid.h"

namespace kai
{

    class w_PCDownSample : public w_ModuleBase
    {
    public:
        w_PCDownSample();
        virtual ~w_PCDownSample();

        virtual bool loadConfig(void) override;
        bool link(InstanceMgr *pM) override;
        bool saveConfig(bool bExport) override;
        virtual bool start(void);
        virtual bool check(void);

    private:
        virtual void update(void);
        void updateFilter(void);
        static void *getUpdate(void *pInstance)
        {
            ((w_PCDownSample *)pInstance)->update();
            return NULL;
        }

    protected:
        w_TransformRigid *m_pTf = nullptr;
        float m_rVoxel = 0.1;
    };

}
#endif
