#ifndef OPENKAI_PRIMITIVE_RING_BUFFER_H
#define OPENKAI_PRIMITIVE_RING_BUFFER_H

#include "../Base/macro.h"

namespace kai
{

    template <typename T>
    struct RingBuffer
    {
        bool alloc(int nP)
        {
            IF_F(nP <= 0);

            m_pT = new T[nP];
            NULL_F(m_pT);

            m_nT = nP;
            return true;
        }

        void release(void)
        {
            delete[] m_pT;
            m_pT = nullptr;

            m_nT = 0;
            m_iT = 0;
        }

        void clear(void)
        {
            NULL_(m_pT);
            IF_(m_nT <= 0);

            m_iT = 0;
            for (int i = 0; i < m_nT; i++)
            {
                m_pT[i].clear();
            }
        }

        void add(const T &value)
        {
            NULL_(m_pT);
            IF_(m_nT <= m_iT);

            m_pT[m_iT] = value;
            iInc();
        }

        void iInc(void)
        {
            if (++m_iT >= m_nT)
            {
                m_iT = 0;
            }
        }

        int iLastT(void)
        {
            OPENKAI_RETURN_IF(m_iT <= 0, 0);
            return m_iT - 1;
        }

        int nT(void)
        {
            return m_nT;
        }

        int iDec(int idx)
        {
            if (--idx < 0)
            {
                idx = m_nT - 1;
            }

            return idx;
        }

        T *get(int idx)
        {
            NULL_N(m_pT);
            IF_N(m_nT <= idx);

            return &m_pT[idx];
        }

        T *m_pT = nullptr;
        int m_nT = 0;
        int m_iT = 0;
    };

}
#endif
