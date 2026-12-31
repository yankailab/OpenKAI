#ifndef OPENKAI_SENSOR_IMU_IMU_PREVIEW_H
#define OPENKAI_SENSOR_IMU_IMU_PREVIEW_H

#include "../../Dependencies/SensorFusion/SensorFusion.h"

#include <Eigen/Geometry>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>
#include <cmath>

namespace kai
{
    // A viewer-only snapshot. The original samples still go independently to
    // d_IMUStream; preview reads and fusion never consume the SLAM input queues.
    class IMUPreview
    {
    public:
        struct Snapshot
        {
            Eigen::Vector3f m_gyro = Eigen::Vector3f::Zero();
            Eigen::Vector3f m_acc = Eigen::Vector3f::Zero();
            uint64_t m_tGyro = 0;
            uint64_t m_tAcc = 0;
            uint64_t m_tFusion = 0;
            Eigen::Quaterniond m_quaternion = Eigen::Quaterniond::Identity();
            Eigen::Vector3d m_rpy = Eigen::Vector3d::Zero();
            bool m_orientationValid = false;
        };

        void reset()
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_snapshot = Snapshot{};
            resetFusion();
        }

        void addAcc(const Eigen::Vector3f &acc, uint64_t captureNs)
        {
            if (!captureNs || !acc.allFinite())
            {
                return;
            }
            std::lock_guard<std::mutex> lock(m_mutex);
            if (captureNs == m_snapshot.m_tAcc)
            {
                return;
            }
            if (discontinuity(captureNs, m_snapshot.m_tAcc))
            {
                resetFusion();
            }
            m_snapshot.m_acc = acc;
            m_snapshot.m_tAcc = captureNs;
        }

        void addGyro(const Eigen::Vector3f &gyro, uint64_t captureNs)
        {
            if (!captureNs || !gyro.allFinite())
            {
                return;
            }
            std::lock_guard<std::mutex> lock(m_mutex);
            if (captureNs == m_snapshot.m_tGyro)
            {
                return;
            }
            if (discontinuity(captureNs, m_snapshot.m_tGyro))
            {
                resetFusion();
            }
            m_snapshot.m_gyro = gyro;
            m_snapshot.m_tGyro = captureNs;

            const uint64_t skew = captureNs >= m_snapshot.m_tAcc
                ? captureNs - m_snapshot.m_tAcc : m_snapshot.m_tAcc - captureNs;
            const float accNorm2 = m_snapshot.m_acc.squaredNorm();
            if (!m_snapshot.m_tAcc || skew > kAccToleranceNs ||
                !std::isfinite(accNorm2) || accNorm2 < 1.0e-12f)
            {
                resetFusion();
                return;
            }

            const uint64_t previous = m_snapshot.m_tFusion;
            m_snapshot.m_tFusion = captureNs;
            if (!previous)
            {
                return;
            }

            // Gyroscope input is radians/s and acceleration is m/s^2. Capture
            // timestamps determine dt; the preview/websocket rate does not.
            const float dt = static_cast<float>(captureNs - previous) * 1.0e-9f;
            const auto &acc = m_snapshot.m_acc;
            m_fusion->MahonyUpdate(gyro.x(), gyro.y(), gyro.z(),
                                   acc.x(), acc.y(), acc.z(), dt);
            const float *pQuat = m_fusion->getQuat(); // SF order: w, x, y, z.
            Eigen::Quaterniond orientation(pQuat[0], pQuat[1], pQuat[2], pQuat[3]);
            if (!orientation.coeffs().allFinite() || orientation.norm() < 1.0e-12)
            {
                resetFusion();
                return;
            }
            m_snapshot.m_quaternion = orientation.normalized();
            // ZYX decomposition returns yaw/pitch/roll; publish roll/pitch/yaw.
            m_snapshot.m_rpy = m_snapshot.m_quaternion.toRotationMatrix()
                .canonicalEulerAngles(2, 1, 0).reverse();
            m_snapshot.m_orientationValid = m_snapshot.m_rpy.allFinite();
            if (!m_snapshot.m_orientationValid)
            {
                resetFusion();
            }
        }

        Snapshot snapshot() const
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_snapshot;
        }

    private:
        static constexpr uint64_t kAccToleranceNs = 50000000;
        static constexpr uint64_t kMaxGapNs = 500000000;

        static bool discontinuity(uint64_t current, uint64_t previous)
        {
            return previous && (current < previous || current - previous > kMaxGapNs);
        }

        // Caller owns m_mutex. Reconstruct SF instead of copying its lazily
        // initialized angle cache and scratch storage from a temporary.
        void resetFusion()
        {
            m_fusion.emplace();
            m_snapshot.m_tFusion = 0;
            m_snapshot.m_quaternion.setIdentity();
            m_snapshot.m_rpy.setZero();
            m_snapshot.m_orientationValid = false;
        }

        mutable std::mutex m_mutex;
        Snapshot m_snapshot;
        std::optional<SF> m_fusion{std::in_place};
    };
}

#endif
