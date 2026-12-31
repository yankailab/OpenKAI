#include "w_SwarmCtrl.h"

namespace kai
{

    w_SwarmCtrl::w_SwarmCtrl()
    {
    }

    w_SwarmCtrl::~w_SwarmCtrl()
    {
    }

    bool w_SwarmCtrl::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());

//        jKv(j, "myID", m_node.m_id);

        return true;
    }

    bool w_SwarmCtrl::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_SwarmCtrl::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));

        return true;
    }

    bool w_SwarmCtrl::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_SwarmCtrl::check(void)
    {
        return this->w_ModuleBase::check();
    }

    void w_SwarmCtrl::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

        }
    }

    void w_SwarmCtrl::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
    }

}
