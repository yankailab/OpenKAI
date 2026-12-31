#include "w_XBee.h"

namespace kai
{

    w_XBee::w_XBee()
    {
    }

    w_XBee::~w_XBee()
    {
    }

    bool w_XBee::loadConfig(void)
    {
        IF_F(!this->w_ProtocolBase::loadConfig());
        const json &config = *m_pJ;

        string addr = "";
        jKv(config, "myAddr", addr);
        m_myAddr = getAddr(addr);

        return true;
    }

    bool w_XBee::saveConfig(bool bExport)
    {
        IF_F(!w_ProtocolBase::saveConfig(false));

        json &config = *m_pJ;
        std::ostringstream address;
        address << std::hex << m_myAddr;
        config["myAddr"] = address.str();

        OPENKAI_RETURN_IF(!bExport, true);
        return m_pJcfg->saveToFile();
    }

    bool w_XBee::link(InstanceMgr *pM)
    {
        IF_F(!this->w_ProtocolBase::link(pM));

        return true;
    }

    bool w_XBee::start(void)
    {
        NULL_F(m_pT);
        NULL_F(m_pTr);
        IF_F(!m_pT->startThread(getUpdateW, this));
        return m_pTr->startThread(getUpdateR, this);
    }

    bool w_XBee::check(void)
    {
        return this->w_ProtocolBase::check();
    }

    void w_XBee::console(void *pConsole)
    {
        NULL_(pConsole);
        this->w_ProtocolBase::console(pConsole);

        (static_cast<w_Console *>(pConsole))
            ->addMsg(check() ? "d_BytePacketStream linked" : "d_BytePacketStream unavailable", 0);
    }

    uint64_t w_XBee::getMyAddr(void)
    {
        return m_myAddr;
    }

    uint64_t w_XBee::getAddr(const string &sAddr)
    {
        return strtoull(sAddr.c_str(), nullptr, 16);
    }

    bool w_XBee::setCbReceivePacket(CbXBeeReceivePacket pCb, void *pInst)
    {
        NULL_F(pInst);

        m_cbReceivePacket.set(pCb, pInst);
        return true;
    }

    void w_XBee::send(const string &dest, uint8_t *pB, int nB)
    {
        send(getAddr(dest), pB, nB);
    }

    void w_XBee::send(uint64_t dest, uint8_t *pB, int nB)
    {
        IF_(!check());
        NULL_(pB);
        IF_(nB == 0);

        XBFrameTransitRequest frame;
        frame.m_destAddr = dest;
        frame.encode(pB, nB);

        NULL_(m_pBpStreamout);
        m_pBpStreamout->add({{vector<uint8_t>(frame.m_pF, frame.m_pF + frame.m_nF), getTns()}});
    }

    void w_XBee::updateMesh(void)
    {
        IF_(!check());
    }

    bool w_XBee::readFrame(XBFrame *pF)
    {
        IF_F(!check());
        NULL_F(pF);

        uint8_t byte;
        while (readByte(&byte))
        {
            const bool bComplete = pF->input(byte);

            OPENKAI_RETURN_IF(bComplete, true);
        }

        return false;
    }

    void w_XBee::handleFrame(XBFrame *pF)
    {
        NULL_(pF);

        const uint8_t fType = pF->m_pB[3];

        if (fType == 0x90)
        {
            // Receive Packet
            XBFrameReceivePacket rP;
            IF_(!rP.decode(pF->m_pB, pF->m_iB));

            m_cbReceivePacket.call(rP);
        }
        else if (fType == 0x88)
        {
            // AT command Response
        }
        else if (fType == 0x8A)
        {
            // Modem Status
        }
        else if (fType == 0x8B)
        {
            // Transmit Status
        }
        else if (fType == 0x8D)
        {
            // Route information packet
        }
        else if (fType == 0x8E)
        {
            // Aggregate addressing update
        }
        else if (fType == 0x91)
        {
            // Explicit Rx Indicator
        }
        else if (fType == 0x92)
        {
            // IO Data Sample Rx Indicator
        }
        else if (fType == 0x95)
        {
            // Node Identification Indicator
        }
        else if (fType == 0x97)
        {
            // Remote AT Command Response
        }
    }

    void w_XBee::updateW(void)
    {
        while (m_pT->bRun())
        {
            m_pT->autoFPS();

            updateMesh();
        }
    }

    void w_XBee::updateR(void)
    {
        XBFrame xbFrame;
        xbFrame.clear();

        while (m_pTr->bRun())
        {
            if (readFrame(&xbFrame))
            {
                handleFrame(&xbFrame);
                xbFrame.clear();
            }
            else
            {
                m_pTr->autoFPS();
            }
        }
    }
}
