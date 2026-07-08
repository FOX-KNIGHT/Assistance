// KinematicsEngine.cpp - Monocular 3D Kinematics Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "KinematicsEngine.h"
#include <cmath>
#include <algorithm>
#include <sstream>
#include <iomanip>

KinematicsEngine::KinematicsEngine(float focalLengthPx, float frameWidth)
    : m_focalLengthPx(focalLengthPx), m_frameCenterXPx(frameWidth * 0.5f) {
}

KinematicState KinematicsEngine::EstimateKinematics(const cv::Rect& currBox, const cv::Rect& prevBox,
                                                    float dtSeconds, float knownPhysicalHeightMeters) {
    KinematicState state = { 0 };

    float currBoxH = (std::max)(1.0f, (float)currBox.height);
    state.depthZ = (knownPhysicalHeightMeters * m_focalLengthPx) / currBoxH;

    float boxCenterX = currBox.x + currBox.width * 0.5f;
    float offsetXPx = boxCenterX - m_frameCenterXPx;
    state.lateralX = (offsetXPx * state.depthZ) / m_focalLengthPx;

    if (dtSeconds > 0.001f && prevBox.width > 0 && prevBox.height > 0) {
        float prevBoxH = (std::max)(1.0f, (float)prevBox.height);
        float prevDepthZ = (knownPhysicalHeightMeters * m_focalLengthPx) / prevBoxH;
        float prevBoxCenterX = prevBox.x + prevBox.width * 0.5f;
        float prevLateralX = ((prevBoxCenterX - m_frameCenterXPx) * prevDepthZ) / m_focalLengthPx;

        state.velocityZ = (state.depthZ - prevDepthZ) / dtSeconds;
        state.velocityX = (state.lateralX - prevLateralX) / dtSeconds;
    } else {
        state.velocityZ = 0.0f;
        state.velocityX = 0.0f;
    }

    // Time-To-Collision estimation
    if (state.velocityZ < -0.15f && state.depthZ > 0.1f) {
        state.timeToCollision = state.depthZ / std::fabs(state.velocityZ);
        state.isCollisionHazard = (state.timeToCollision <= 2.5f && std::fabs(state.lateralX) <= 0.85f);
    } else {
        state.timeToCollision = 99.9f;
        state.isCollisionHazard = false;
    }

    return state;
}

std::string KinematicsEngine::FormatTTC(float ttc) {
    if (ttc >= 90.0f) return "Safe";
    std::ostringstream ss;
    ss << std::fixed << std::setprecision(1) << ttc << "s";
    return ss.str();
}
