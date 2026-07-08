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

    for (const auto& obs : obstacles) {
        float depthZ = obs.kinematics.depthZ;
        if (depthZ > 4.5f) continue; // Ignore far objects

        // True egocentric physical span calculation:
        // Compute the lateral position (meters) of the left and right edges of the obstacle box
        float leftEdgePx = (float)obs.bbox.x - 320.0f;
        float rightEdgePx = (float)(obs.bbox.x + obs.bbox.width) - 320.0f;
        float leftEdgeLatX = (leftEdgePx * depthZ) / 600.0f;
        float rightEdgeLatX = (rightEdgePx * depthZ) / 600.0f;

        // Walking corridor center is [-0.58m, +0.58m] around the user
        // If the obstacle span overlaps [-0.58m, +0.58m], it IS in our walking path!
        if (rightEdgeLatX >= -0.58f && leftEdgeLatX <= 0.58f) {
            status.centerOccupied = true;
            if (depthZ < status.closestCenterDepthMeters) {
                status.closestCenterDepthMeters = depthZ;
            }
        }
        if (leftEdgeLatX < -0.35f) {
            status.leftOccupied = true;
        }
        if (rightEdgeLatX > 0.35f) {
            status.rightOccupied = true;
        }
    }

    // Decision Logic for Navigation Command
    if (status.centerOccupied) {
        if (status.closestCenterDepthMeters <= 2.2f || (status.leftOccupied && status.rightOccupied)) {
            status.recommendedCommand = NavigationCommand::STOP_IMMEDIATE;
        } else if (!status.rightOccupied) {
            status.recommendedCommand = NavigationCommand::MOVE_RIGHT;
        } else if (!status.leftOccupied) {
            status.recommendedCommand = NavigationCommand::MOVE_LEFT;
        } else {
            status.recommendedCommand = NavigationCommand::STOP_IMMEDIATE;
        }
    } else {
        if (status.leftOccupied || status.rightOccupied) {
            status.recommendedCommand = NavigationCommand::CAUTION_SLOW;
        } else {
            status.recommendedCommand = NavigationCommand::CLEAR_CORRIDOR;
        }
    }

    status.voicePrompt = CommandToVoiceString(status.recommendedCommand, status.closestCenterDepthMeters);
    return status;
}

std::wstring OccupancyGrid::CommandToVoiceString(NavigationCommand cmd, float closestDepth) {
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(1);

    switch (cmd) {
    case NavigationCommand::STOP_IMMEDIATE:
        if (closestDepth < 1.4f) {
            ss << L"EMERGENCY STOP! Immediate obstacle at " << closestDepth << L" meters!";
        } else {
            ss << L"STOP! Hazard at " << closestDepth << L" meters ahead!";
        }
        break;
    case NavigationCommand::MOVE_RIGHT:
        ss << L"Obstacle ahead. Sidestep Right.";
        break;
    case NavigationCommand::MOVE_LEFT:
        ss << L"Obstacle ahead. Sidestep Left.";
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
