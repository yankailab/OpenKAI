#include "_SwarmCtrl.h"

namespace kai
{

    _SwarmCtrl::_SwarmCtrl()
    {
    }

    _SwarmCtrl::~_SwarmCtrl()
    {
    }

    bool _SwarmCtrl::loadConfig(void)
    {
        IF_F(!this->w_ModuleBase::loadConfig());

//        jKv(j, "myID", m_node.m_id);

        return true;
    }

    bool _SwarmCtrl::saveConfig(bool bExport)
    {
        IF_F(!w_ModuleBase::saveConfig(false));

        IF__(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool _SwarmCtrl::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ModuleBase::link(pM));

        return true;
    }

    bool _SwarmCtrl::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool _SwarmCtrl::check(void)
    {
        return this->w_ModuleBase::check();
    }

    void _SwarmCtrl::update(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

        }
    }

    void _SwarmCtrl::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ModuleBase::console(pConsole);
    }

}
