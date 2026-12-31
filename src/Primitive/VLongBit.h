#ifndef OPENKAI_PRIMITIVE_V_LONG_BIT_H
#define OPENKAI_PRIMITIVE_V_LONG_BIT_H

#include "../Base/platform.h"
#include "../Base/macro.h"

#include <limits>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace kai
{
    class VLongBit
    {
    public:
        VLongBit(void)
        {
            clear();
        }

        void clear(void)
        {
            m_vP.clear();
        }

        const vector<uint64_t> &getVp(void) const
        {
            return m_vP;
        }

        // set bit = 1
        inline void set(uint64_t bit)
        {
            const uint64_t bitIdx = bit;
            auto it = std::lower_bound(m_vP.begin(), m_vP.end(), bitIdx);
            if (it == m_vP.end() || *it != bitIdx)
            {
                m_vP.insert(it, bitIdx);
            }
        }

        // clear bit = 0
        inline void unset(uint64_t bit)
        {
            const uint64_t bitIdx = bit;
            auto it = std::lower_bound(m_vP.begin(), m_vP.end(), bitIdx);
            if (it != m_vP.end() && *it == bitIdx)
            {
                m_vP.erase(it);
            }
        }

        // return 1 if set, else 0
        inline uint8_t get(uint64_t bit) const
        {
            const uint64_t bitIdx = bit;
            auto it = std::lower_bound(m_vP.begin(), m_vP.end(), bitIdx);
            return (it != m_vP.end() && *it == bitIdx) ? 1 : 0;
        }

        // XOR = symmetric difference
        VLongBit &operator^=(const VLongBit &other)
        {
            vector<uint64_t> out;
            out.reserve(m_vP.size() + other.m_vP.size());

            size_t leftIdx = 0;
            size_t rightIdx = 0;
            while (leftIdx < m_vP.size() && rightIdx < other.m_vP.size())
            {
                if (m_vP[leftIdx] < other.m_vP[rightIdx])
                {
                    out.push_back(m_vP[leftIdx++]);
                }
                else if (other.m_vP[rightIdx] < m_vP[leftIdx])
                {
                    out.push_back(other.m_vP[rightIdx++]);
                }
                else
                {
                    ++leftIdx;
                    ++rightIdx;
                }
            }

            while (leftIdx < m_vP.size())
            {
                out.push_back(m_vP[leftIdx++]);
            }
            while (rightIdx < other.m_vP.size())
            {
                out.push_back(other.m_vP[rightIdx++]);
            }

            m_vP.swap(out);
            return *this;
        }

        // AND = intersection
        VLongBit &operator&=(const VLongBit &other)
        {
            vector<uint64_t> out;
            out.reserve((m_vP.size() < other.m_vP.size()) ? m_vP.size() : other.m_vP.size());

            size_t leftIdx = 0;
            size_t rightIdx = 0;
            while (leftIdx < m_vP.size() && rightIdx < other.m_vP.size())
            {
                if (m_vP[leftIdx] < other.m_vP[rightIdx])
                {
                    ++leftIdx;
                }
                else if (other.m_vP[rightIdx] < m_vP[leftIdx])
                {
                    ++rightIdx;
                }
                else
                {
                    out.push_back(m_vP[leftIdx]);
                    ++leftIdx;
                    ++rightIdx;
                }
            }

            m_vP.swap(out);
            return *this;
        }

        // OR = union
        VLongBit &operator|=(const VLongBit &other)
        {
            vector<uint64_t> out;
            out.reserve(m_vP.size() + other.m_vP.size());

            size_t leftIdx = 0;
            size_t rightIdx = 0;
            while (leftIdx < m_vP.size() && rightIdx < other.m_vP.size())
            {
                if (m_vP[leftIdx] < other.m_vP[rightIdx])
                {
                    out.push_back(m_vP[leftIdx++]);
                }
                else if (other.m_vP[rightIdx] < m_vP[leftIdx])
                {
                    out.push_back(other.m_vP[rightIdx++]);
                }
                else
                {
                    out.push_back(m_vP[leftIdx]);
                    ++leftIdx;
                    ++rightIdx;
                }
            }

            while (leftIdx < m_vP.size())
            {
                out.push_back(m_vP[leftIdx++]);
            }
            while (rightIdx < other.m_vP.size())
            {
                out.push_back(other.m_vP[rightIdx++]);
            }

            m_vP.swap(out);
            return *this;
        }

        friend VLongBit operator^(VLongBit left, const VLongBit &right)
        {
            left ^= right;
            return left;
        }

        friend VLongBit operator&(VLongBit left, const VLongBit &right)
        {
            left &= right;
            return left;
        }

        friend VLongBit operator|(VLongBit left, const VLongBit &right)
        {
            left |= right;
            return left;
        }

        bool operator==(const VLongBit &other) const
        {
            return m_vP == other.m_vP;
        }

        bool operator!=(const VLongBit &other) const
        {
            return !(*this == other);
        }

        // compare as big unsigned integer: highest set bit wins
        bool operator<(const VLongBit &other) const
        {
            size_t leftIdx = m_vP.size();
            size_t rightIdx = other.m_vP.size();

            while (leftIdx > 0 || rightIdx > 0)
            {
                OPENKAI_RETURN_IF(leftIdx == 0, true);
                IF_F(rightIdx == 0);

                const uint64_t a = m_vP[leftIdx - 1];
                const uint64_t b = other.m_vP[rightIdx - 1];

                if (a == b)
                {
                    --leftIdx;
                    --rightIdx;
                    continue;
                }

                return a < b;
            }

            return false;
        }

        bool operator>(const VLongBit &other) const
        {
            return other < *this;
        }

        bool operator<=(const VLongBit &other) const
        {
            return !(*this > other);
        }

        bool operator>=(const VLongBit &other) const
        {
            return !(*this < other);
        }

        // subset test: all bits in *this are also in v
        bool bSubsetOf(const VLongBit &other) const
        {
            size_t leftIdx = 0;
            size_t rightIdx = 0;

            while (leftIdx < m_vP.size() && rightIdx < other.m_vP.size())
            {
                if (m_vP[leftIdx] == other.m_vP[rightIdx])
                {
                    ++leftIdx;
                    ++rightIdx;
                }
                else if (m_vP[leftIdx] > other.m_vP[rightIdx])
                {
                    ++rightIdx;
                }
                else
                {
                    return false;
                }
            }

            return leftIdx == m_vP.size();
        }

        bool bIntersects(const VLongBit &other) const
        {
            size_t leftIdx = 0;
            size_t rightIdx = 0;

            while (leftIdx < m_vP.size() && rightIdx < other.m_vP.size())
            {
                OPENKAI_RETURN_IF(m_vP[leftIdx] == other.m_vP[rightIdx], true);

                if (m_vP[leftIdx] < other.m_vP[rightIdx])
                {
                    ++leftIdx;
                }
                else
                {
                    ++rightIdx;
                }
            }

            return false;
        }

        // shift all set-bit positions upward
        void shiftL(uint64_t shift)
        {
            if (shift == 0 || m_vP.empty())
            {
                return;
            }

            const uint64_t maxP = std::numeric_limits<uint64_t>::max() - shift;
            size_t writeIdx = 0;
            for (size_t r = 0; r < m_vP.size(); ++r)
            {
                if (m_vP[r] <= maxP)
                {
                    m_vP[writeIdx++] = m_vP[r] + shift;
                }
            }
            m_vP.resize(writeIdx);
        }

        // shift all set-bit positions downward, dropping negatives
        void shiftR(uint64_t shift)
        {
            if (shift == 0 || m_vP.empty())
            {
                return;
            }

            size_t writeIdx = 0;
            for (size_t r = 0; r < m_vP.size(); ++r)
            {
                if (m_vP[r] >= shift)
                {
                    m_vP[writeIdx++] = m_vP[r] - shift;
                }
            }
            m_vP.resize(writeIdx);
        }

        VLongBit &operator<<=(uint64_t shift)
        {
            shiftL(shift);
            return *this;
        }

        VLongBit &operator>>=(uint64_t shift)
        {
            shiftR(shift);
            return *this;
        }

        friend VLongBit operator<<(VLongBit bits, uint64_t shift)
        {
            bits.shiftL(shift);
            return bits;
        }

        friend VLongBit operator>>(VLongBit bits, uint64_t shift)
        {
            bits.shiftR(shift);
            return bits;
        }

    private:
        vector<uint64_t> m_vP; // sorted unique positions of bits equal to 1
    };
}

#endif
