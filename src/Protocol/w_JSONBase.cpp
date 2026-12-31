#include "w_JSONBase.h"
#include "../Instance/JsonOrder.h"

#include <openssl/evp.h>

namespace kai
{

    w_JSONBase::w_JSONBase()
    {
    }

    w_JSONBase::~w_JSONBase()
    {
    }

    bool w_JSONBase::loadConfig(void)
    {
        IF_F(!this->w_ProtocolBase::loadConfig());
        const json &config = *m_pJ;

        jKv(config, "msgFinishSend", m_msgFinishSend);
        jKv(config, "msgFinishRecv", m_msgFinishRecv);

        uint64_t intervalNs = kNsPerSec;
        jKv(config, "ieSendHB", intervalNs);
        m_ieSendHB.init(intervalNs);

        return true;
    }

    bool w_JSONBase::saveConfig(bool bExport)
    {
        IF_F(!w_ProtocolBase::saveConfig(false));

        json &config = *m_pJ;
        config["msgFinishSend"] = m_msgFinishSend;
        config["msgFinishRecv"] = m_msgFinishRecv;
        config["ieSendHB"] = m_ieSendHB.m_tInterval;

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_JSONBase::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ProtocolBase::link(pM));

        return true;
    }

    bool w_JSONBase::start(void)
    {
        NULL_F(m_pT);
        NULL_F(m_pTr);
        IF_F(!m_pT->startThread(getUpdateW, this));
        return m_pTr->startThread(getUpdateR, this);
    }

    bool w_JSONBase::check(void)
    {
        return this->w_ProtocolBase::check();
    }

    void w_JSONBase::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ProtocolBase::console(pConsole);

        (static_cast<w_Console *>(pConsole))
            ->addMsg(check() ? "d_BytePacketStream linked" : "d_BytePacketStream unavailable", 1);
    }

    bool w_JSONBase::sendJson(const json &message)
    {
        IF_F(!check());
        IF_F(!message.is_object());

        string msg = JsonOrder::dumpReply(message) + m_msgFinishSend;
        NULL_F(m_pBpStreamout);
        m_pBpStreamout->add({{vector<uint8_t>(msg.begin(), msg.end()), getTns()}});
        return true;
    }

    void w_JSONBase::send(void)
    {
        IF_(!check());

        if (m_ieSendHB.update(m_pT->getTfromNs()))
        {
            // sendHeartbeat();
        }
    }

    void w_JSONBase::sendHeartbeat(void)
    {
        json message = json::object();
        message["id"] = i2str(1);
        message["cmd"] = "heartbeat";
        message["t"] = li2str(m_pT->getTfromNs());

        sendJson(message);
    }

    bool w_JSONBase::recvJson(string *pStr)
    {
        IF_F(!check());
        NULL_F(pStr);

        const size_t nStrFinish = m_msgFinishRecv.length();
        uint8_t byte;
        while (readByte(&byte))
        {
            *pStr += byte;
            IF_CONT(pStr->length() <= nStrFinish);
            IF_CONT(pStr->compare(pStr->length() - nStrFinish, nStrFinish, m_msgFinishRecv) != 0);

            pStr->erase(pStr->length() - nStrFinish, nStrFinish);
            LOG_I("Received: " + *pStr);
            return true;
        }

        return false;
    }

    void w_JSONBase::handleJson(const string &str)
    {
    }

    void w_JSONBase::md5(const string &str, string *pDigest)
    {
        unsigned char digest[EVP_MAX_MD_SIZE];
        unsigned int nDigest = 0;
        const int result = EVP_Digest(
            str.data(), str.length(), digest, &nDigest, EVP_md5(), nullptr);
        IF_(!result);

        string strD(reinterpret_cast<char *>(digest), nDigest);
        *pDigest = strD;
        LOG_I("md5: " + *pDigest);
    }

    bool w_JSONBase::str2JSON(const string &str, json &node)
    {
        JsonCfg jCfg;
        IF_F(!jCfg.parseStr(str));
        node = *jCfg.getJson();

        IF_F(!node.is_object());

        return true;
    }

    void w_JSONBase::updateW(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            send();
        }
    }

    void w_JSONBase::updateR(void)
    {
        string strR = "";

        while (m_pTr->bRun())
        {
            if (!recvJson(&strR))
            {
                m_pTr->autoFPS();
                continue;
            }

            handleJson(strR);
            strR.clear();
            m_nCMDrecv++;
        }
    }

}
