#pragma once
#include <Arduino.h>

// Log level values
#define SLIDGET_LOG_LEVEL_NONE 0
#define SLIDGET_LOG_LEVEL_ERROR 1
#define SLIDGET_LOG_LEVEL_INFO 2
#define SLIDGET_LOG_LEVEL_DEBUG 3

#ifndef SLIDGET_LOG_LEVEL
// Default to INFO if not defined in build flags
#define SLIDGET_LOG_LEVEL SLIDGET_LOG_LEVEL_INFO
#endif

#if SLIDGET_LOG_LEVEL >= SLIDGET_LOG_LEVEL_DEBUG
#define LOG_DEBUG(msg)       \
    do                       \
    {                        \
        Serial.println(msg); \
    } while (0)
#else
#define LOG_DEBUG(msg) \
    do                 \
    {                  \
    } while (0)
#endif

#if SLIDGET_LOG_LEVEL >= SLIDGET_LOG_LEVEL_INFO
#define LOG_INFO(msg)        \
    do                       \
    {                        \
        Serial.println(msg); \
    } while (0)
#define LOG_WARN(msg)        \
    do                       \
    {                        \
        Serial.println(msg); \
    } while (0)
#else
#define LOG_INFO(msg) \
    do                \
    {                 \
    } while (0)
#define LOG_WARN(msg) \
    do                \
    {                 \
    } while (0)
#endif

#if SLIDGET_LOG_LEVEL >= SLIDGET_LOG_LEVEL_ERROR
#define LOG_ERROR(msg)       \
    do                       \
    {                        \
        Serial.println(msg); \
    } while (0)
#else
#define LOG_ERROR(msg) \
    do                 \
    {                  \
    } while (0)
#endif
