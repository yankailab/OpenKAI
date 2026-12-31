/*
 * macro.h
 *
 *  Created on: Nov 21, 2016
 *      Author: yankai
 */

#ifndef OPENKAI_BASE_MACRO_H
#define OPENKAI_BASE_MACRO_H

#ifdef USE_GLOG
#define LOG_(x)         \
    {                   \
        LOG(INFO) << x; \
    }
#define LOG_I(x)                                   \
    if (m_bLog)                                    \
    {                                              \
        LOG(INFO) << this->getName() << ": " << x; \
    }
#define LOG_E(x)                                    \
    {                                               \
        LOG(ERROR) << this->getName() << ": " << x; \
    }
#define LOG_F(x)                                    \
    {                                               \
        LOG(FATAL) << this->getName() << ": " << x; \
    }
#else
#define LOG_(x)                    \
    {                              \
        std::string s = x;              \
        printf("%s\n", s.c_str()); \
    }
#define LOG_I(x)                               \
    if (m_bLog)                                \
    {                                          \
        std::string s = this->getName() + ": " + x; \
        printf("%s\n", s.c_str());             \
    }
#define LOG_E(x)                               \
    {                                          \
        std::string s = this->getName() + ": " + x; \
        printf("%s\n", s.c_str());             \
    }
#define LOG_F(x)                               \
    {                                          \
        std::string s = this->getName() + ": " + x; \
        printf("%s\n", s.c_str());             \
    }
#endif

#define IF_(x)  \
    if (x)      \
    {           \
        return; \
    }
#define IF_F(x)       \
    if (x)            \
    {                 \
        return false; \
    }
#define IF_N(x)         \
    if (x)              \
    {                   \
        return nullptr; \
    }
#define OPENKAI_RETURN_IF(x, y) \
    if (x)         \
    {              \
        return y;  \
    }
#define IF_CONT(x) \
    if (x)         \
    {              \
        continue;  \
    }

#define IF_Le_(x, y) \
    if (x)           \
    {                \
        LOG_E(y);    \
        return;      \
    }

#define OPENKAI_LOG_RETURN_IF(x, y, z) \
    if (x)               \
    {                    \
        LOG_E(y);        \
        return z;        \
    }

#define IF_Le_F(x, y) \
    if (x)            \
    {                 \
        LOG_E(y);     \
        return false; \
    }

#define NULL_(x)      \
    if (x == nullptr) \
    {                 \
        return;       \
    }
#define NULL_F(x)     \
    if (x == nullptr) \
    {                 \
        return false; \
    }
#define NULL_N(x)       \
    if (x == nullptr)   \
    {                   \
        return nullptr; \
    }
#define OPENKAI_RETURN_IF_NULL(x, y)  \
    if (x == nullptr) \
    {                 \
        return y;     \
    }

#define DEL_ARRAY(x) \
    if (x)           \
    {                \
        delete[] x;  \
        x = nullptr; \
    }
#define DEL(x)       \
    if (x)           \
    {                \
        delete x;    \
        x = nullptr; \
    }
#define OPENKAI_SWAP(x, y, t) \
    {                 \
        t = x;        \
        x = y;        \
        y = t;        \
    }

#endif
