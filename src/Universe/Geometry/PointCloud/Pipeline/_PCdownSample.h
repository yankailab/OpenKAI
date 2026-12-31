/*
 * _PCdownSample.h
 *
 *  Created on: Feb 7, 2021
 *      Author: yankai
 */

#ifndef OpenKAI_src_Universe_Geometry_PointCloud_PCdownSample_H_
#define OpenKAI_src_Universe_Geometry_PointCloud_PCdownSample_H_

#include "../../../_TransformRigid.h"

namespace kai
{

    class _PCdownSample : public w_ModuleBase
    {
    public:
        _PCdownSample();
        virtual ~_PCdownSample();

        virtual bool loadConfig(void) override;
        bool link(InstanceMgr *pM) override;
        bool saveConfig(bool bExport) override;
        virtual bool start(void);
        virtual bool check(void);

    private:
        virtual void update(void);
        void updateFilter(void);
        static void *getUpdate(void *This)
        {
            ((_PCdownSample *)This)->update();
            return NULL;
        }

    protected:
        _TransformRigid *m_pTf = nullptr;
        float m_rVoxel = 0.1;
    };

}
#endif
