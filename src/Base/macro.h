// macro.h
// Created on: Nov 21, 2016
// Author: yankai

#ifndef OPENKAI_BASE_MACRO_H
#define OPENKAI_BASE_MACRO_H

#ifdef USE_GLOG
#define LOG_(message)         \
    {                         \
        LOG(INFO) << message; \
    }
#define LOG_I(message)                                   \
    if (m_bLog)                                          \
    {                                                    \
        LOG(INFO) << this->getName() << ": " << message; \
    }
#define LOG_E(message)                                    \
    {                                                     \
        LOG(ERROR) << this->getName() << ": " << message; \
    }
#define LOG_F(message)                                    \
    {                                                     \
        LOG(FATAL) << this->getName() << ": " << message; \
    }
#else
#include <cstdio>
#include <string>

#define LOG_(message)                        \
    {                                        \
        const std::string logText = message; \
        printf("%s\n", logText.c_str());     \
    }
#define LOG_I(message)                                                \
    if (m_bLog)                                                       \
    {                                                                 \
        const std::string logText = this->getName() + ": " + message; \
        printf("%s\n", logText.c_str());                              \
    }
#define LOG_E(message)                                                \
    {                                                                 \
        const std::string logText = this->getName() + ": " + message; \
        printf("%s\n", logText.c_str());                              \
    }
#define LOG_F(message)                                                \
    {                                                                 \
        const std::string logText = this->getName() + ": " + message; \
        printf("%s\n", logText.c_str());                              \
    }
#endif

#define IF_(condition) \
    if (condition)     \
    {                  \
        return;        \
    }
#define IF_F(condition) \
    if (condition)      \
    {                   \
        return false;   \
    }
#define IF_N(condition) \
    if (condition)      \
    {                   \
        return nullptr; \
    }
#define OPENKAI_RETURN_IF(condition, result) \
    if (condition)                           \
    {                                        \
        return result;                       \
    }
#define IF_CONT(condition) \
    if (condition)         \
    {                      \
        continue;          \
    }

#define IF_Le_(condition, message) \
    if (condition)                 \
    {                              \
        LOG_E(message);            \
        return;                    \
    }

#define OPENKAI_LOG_RETURN_IF(condition, message, result) \
    if (condition)                                        \
    {                                                     \
        LOG_E(message);                                   \
        return result;                                    \
    }

#define IF_Le_F(condition, message) \
    if (condition)                  \
    {                               \
        LOG_E(message);             \
        return false;               \
    }

#define NULL_(pointer)      \
    if (pointer == nullptr) \
    {                       \
        return;             \
    }
#define NULL_F(pointer)     \
    if (pointer == nullptr) \
    {                       \
        return false;       \
    }
#define NULL_N(pointer)     \
    if (pointer == nullptr) \
    {                       \
        return nullptr;     \
    }
#define OPENKAI_RETURN_IF_NULL(pointer, result) \
    if (pointer == nullptr)                     \
    {                                           \
        return result;                          \
    }

#define DEL_ARRAY(pointer) \
    if (pointer)           \
    {                      \
        delete[] pointer;  \
        pointer = nullptr; \
    }
#define DEL(pointer)       \
    if (pointer)           \
    {                      \
        delete pointer;    \
        pointer = nullptr; \
    }
#define OPENKAI_SWAP(left, right, temporary) \
    {                                        \
        temporary = left;                    \
        left = right;                        \
        right = temporary;                   \
    }

#endif
