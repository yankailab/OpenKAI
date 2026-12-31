/*
 * constant.h
 *
 *  Created on: Nov 21, 2016
 *      Author: yankai
 */

#ifndef OPENKAI_BASE_CONSTANT_H
#define OPENKAI_BASE_CONSTANT_H

constexpr int kDefaultFPS = 30;
constexpr double kPI = 3.1415926535897932384626433832795;
constexpr double kOneOverPI = 0.31830988618;
constexpr double kRadPerDeg = 0.0174532925199433;
#define RAD_2_DEG 57.29577951308233

constexpr int kMsPerSec = 1000;
constexpr int kUsPerSec = 1000000;
constexpr int kUsPerMs = 1000;

constexpr long kNsPerSec = 1000000000L;
constexpr int kNsPerMs = 1000000;
constexpr int kNsPerUs = 1000;

constexpr double kUsPerNs = 1e-3;
constexpr double kSecPerUs = 1e-6;
constexpr double kSecPerNs = 1e-9;


constexpr double kDegAround = 360.0;
constexpr double kRadAround = 6.283188;

constexpr char kCR = '\x0d';
constexpr char kLF = '\x0a';

constexpr int kConsoleColTitle = 1;
constexpr int kConsoleColName = 2;
constexpr int kConsoleColFPS = 3;
constexpr int kConsoleColMsg = 4;
constexpr int kConsoleColError = 5;
constexpr int kConsoleXName = 0;
constexpr int kConsoleXFPS = 18;
constexpr int kConsoleXMsg = 30;

constexpr int kFileOpen = 0;
constexpr int kFileReady = 1;
constexpr int kFileReset = 2;
constexpr int kFileError = 3;

#endif
