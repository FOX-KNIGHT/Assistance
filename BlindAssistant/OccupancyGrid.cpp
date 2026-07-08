// OccupancyGrid.cpp - Egocentric Spatial Occupancy Grid Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "OccupancyGrid.h"
#include <algorithm>
#include <cmath>
#include <sstream>
#include <iomanip>

OccupancyGrid::OccupancyGrid(float corridorHalfWidth)
    : m_corridorHalfWidth(corridorHalfWidth) {
}

CorridorZoneStatus OccupancyGrid::EvaluateCorridors(const std::vector<TrackedObstacle>& obstacles) {
    CorridorZoneStatus status = { 0 };
    status.leftOccupied = false;
    status.centerOccupied = false;
    status.rightOccupied = false;
    status.closestCenterDepthMeters = 99.0f;
    status.recommendedSteps = 1;
    status.approachingSpeedMps = 0.0f;
    status.threatLevel = 1; // 1 = Clear routine

    float maxRightEdgeLatX = 0.0f;
    float minLeftEdgeLatX = 0.0f;

    for (const auto& obs : obstacles) {
        float depthZ = obs.kinematics.depthZ;
        if (depthZ > 4.5f) continue; // Ignore far objects

        // True egocentric physical span calculation:
        float leftEdgePx = (float)obs.bbox.x - 320.0f;
        float rightEdgePx = (float)(obs.bbox.x + obs.bbox.width) - 320.0f;
        float leftEdgeLatX = (leftEdgePx * depthZ) / 600.0f;
        float rightEdgeLatX = (rightEdgePx * depthZ) / 600.0f;

        // Closing speed towards camera (-velocityZ if moving toward user)
        float approachSpeed = -obs.kinematics.velocityZ;

        // Walking corridor center is [-0.58m, +0.58m] around the user
        if (rightEdgeLatX >= -0.58f && leftEdgeLatX <= 0.58f) {
            status.centerOccupied = true;
            if (depthZ < status.closestCenterDepthMeters) {
                status.closestCenterDepthMeters = depthZ;
                status.approachingSpeedMps = (std::max)(0.0f, approachSpeed);
                maxRightEdgeLatX = rightEdgeLatX;
                minLeftEdgeLatX = leftEdgeLatX;
            }
        }
        if (leftEdgeLatX < -0.35f) {
            status.leftOccupied = true;
        }
        if (rightEdgeLatX > 0.35f) {
            status.rightOccupied = true;
        }
    }

    // Threat Level Evaluation based on Approaching Speed & Proximity
    if (status.centerOccupied) {
        if (status.closestCenterDepthMeters <= 1.4f || status.approachingSpeedMps >= 0.9f) {
            status.threatLevel = 4; // CRITICAL HIGH URGENCY / FAST APPROACH
        } else if (status.approachingSpeedMps >= 0.25f) {
            status.threatLevel = 3; // DYNAMIC APPROACHING THREAT
        } else {
            status.threatLevel = 2; // STATIC PATH OBSTACLE
        }
    }

    // Exact Step Calculation (Human sidestep = 0.45m / 1.5 ft)
    if (status.centerOccupied) {
        if (status.closestCenterDepthMeters <= 2.1f || (status.leftOccupied && status.rightOccupied)) {
            status.recommendedCommand = NavigationCommand::STOP_IMMEDIATE;
            status.recommendedSteps = 0;
        } else if (!status.rightOccupied) {
            status.recommendedCommand = NavigationCommand::MOVE_RIGHT;
            float clearanceNeeded = (std::max)(0.45f, maxRightEdgeLatX + 0.40f);
            status.recommendedSteps = (int)std::ceil(clearanceNeeded / 0.45f);
            status.recommendedSteps = (std::max)(1, (std::min)(3, status.recommendedSteps));
        } else if (!status.leftOccupied) {
            status.recommendedCommand = NavigationCommand::MOVE_LEFT;
            float clearanceNeeded = (std::max)(0.45f, std::fabs(minLeftEdgeLatX) + 0.40f);
            status.recommendedSteps = (int)std::ceil(clearanceNeeded / 0.45f);
            status.recommendedSteps = (std::max)(1, (std::min)(3, status.recommendedSteps));
        } else {
            status.recommendedCommand = NavigationCommand::STOP_IMMEDIATE;
            status.recommendedSteps = 0;
        }
    } else {
        if (status.leftOccupied || status.rightOccupied) {
            status.recommendedCommand = NavigationCommand::CAUTION_SLOW;
        } else {
            status.recommendedCommand = NavigationCommand::CLEAR_CORRIDOR;
        }
    }

    status.voicePrompt = CommandToVoiceString(status.recommendedCommand, status.closestCenterDepthMeters,
                                              status.recommendedSteps, status.approachingSpeedMps, status.threatLevel);
    return status;
}

std::wstring OccupancyGrid::CommandToVoiceString(NavigationCommand cmd, float closestDepth, int steps, float approachSpeed, int threatLevel) {
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(1);

    switch (cmd) {
    case NavigationCommand::STOP_IMMEDIATE:
        if (threatLevel == 4 && approachSpeed > 0.4f) {
            ss << L"EMERGENCY STOP! Person fast approaching at " << approachSpeed << L" meters per second!";
        } else if (closestDepth < 1.4f) {
            ss << L"EMERGENCY STOP! Immediate obstacle at " << closestDepth << L" meters!";
        } else {
            ss << L"STOP! Hazard at " << closestDepth << L" meters ahead!";
        }
        break;
    case NavigationCommand::MOVE_RIGHT:
        if (threatLevel >= 3 && approachSpeed > 0.2f) {
            ss << L"Person approaching at " << approachSpeed << L" meters per second. Take " << steps << L" step" << (steps > 1 ? L"s" : L"") << L" Right.";
        } else {
            ss << L"Obstacle " << closestDepth << L"m ahead. Take " << steps << L" step" << (steps > 1 ? L"s" : L"") << L" Right.";
        }
        break;
    case NavigationCommand::MOVE_LEFT:
        if (threatLevel >= 3 && approachSpeed > 0.2f) {
            ss << L"Person approaching at " << approachSpeed << L" meters per second. Take " << steps << L" step" << (steps > 1 ? L"s" : L"") << L" Left.";
        } else {
            ss << L"Obstacle " << closestDepth << L"m ahead. Take " << steps << L" step" << (steps > 1 ? L"s" : L"") << L" Left.";
        }
        break;
    case NavigationCommand::CAUTION_SLOW:
        ss << L"Caution side obstacle. Walkway clear.";
        break;
    case NavigationCommand::CLEAR_CORRIDOR:
    default:
        ss << L"Corridor clear ahead.";
        break;
    }
    return ss.str();
}
