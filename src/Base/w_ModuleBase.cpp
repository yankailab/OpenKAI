/*
 * w_ModuleBase.cpp
 *
 *  Created on: Feb 2, 2021
 *      Author: yankai
 */

#include "w_ModuleBase.h"

namespace kai
{

    w_ModuleBase::w_ModuleBase()
    {
    }

    w_ModuleBase::~w_ModuleBase()
    {
        DEL(m_pT);
    }

    bool w_ModuleBase::loadConfig(void)
    {
        IF_F(!this->Base::loadConfig());
        json &j = *m_pJ;

        DEL(m_pT);
        m_pT = createThread(jK(j, "thread"), "thread");
        NULL_F(m_pT);

        return true;
    }

    bool w_ModuleBase::saveConfig(bool bExport)
    {
        IF_F(!Base::saveConfig(false));
        IF_F(m_pT && !m_pT->saveConfig(false));

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    w_Thread *w_ModuleBase::createThread(json *pJ, const string &name)
    {
        IF_N(name.empty() || !m_pJcfg || !m_pJ)

        if (!pJ)
        {
            (*m_pJ)[name] = json::object();
            pJ = &(*m_pJ)[name];
        }
        OPENKAI_LOG_RETURN_IF(!pJ->is_object(), "JSON is not an object: " + name, nullptr);

        w_Thread *pT = new w_Thread();
        pT->setName(name);
        pT->setConfig(m_pJcfg, pJ);
        if (!pT->loadConfig())
        {
            delete pT;
            LOG_E("thread.loadConfig() failed: " + name);
            return nullptr;
        }

        return pT;
    }

    w_Thread *w_ModuleBase::getThread(const string &name)
    {
        NULL_N(m_pT);
        IF_N(m_pT->getName() != name);

        return m_pT;
    }

    bool w_ModuleBase::link(InstanceMgr *pM)
    {
        NULL_F(pM);

        return true;
    }

    bool w_ModuleBase::start(void)
    {
        NULL_F(m_pT);
        return m_pT->startThread(getUpdate, this);
    }

    bool w_ModuleBase::check(void)
    {
        NULL_F(m_pT);

        return true;
    }

    void w_ModuleBase::update(void)
    {
    }

    bool w_ModuleBase::bRun(void)
    {
        IF_F(!check());

        return m_pT->bRun();
    }

    bool w_ModuleBase::bRunning(void)
    {
        IF_F(!check());

        return m_pT->bRunning();
    }

    bool w_ModuleBase::bStopped(void)
    {
        IF_F(!check());

        return m_pT->bStopped();
    }

    void w_ModuleBase::pause(void)
    {
        IF_(!check());

        m_pT->pause();
    }

    void w_ModuleBase::resume(void)
    {
        IF_(!check());

        m_pT->run();
    }

    void w_ModuleBase::catchUp(void)
    {
        IF_(!check());

        m_pT->updateCounter();
        m_pT->run();
    }

    void w_ModuleBase::stop(void)
    {
        IF_(!check());

        m_pT->stop();
    }

    void w_ModuleBase::onPause(void)
    {
    }

    void w_ModuleBase::onResume(void)
    {
    }

    void w_ModuleBase::console(void *pConsole)
    {
        this->Base::console(pConsole);

        NULL_(m_pT);
        m_pT->console(pConsole);
    }

}
