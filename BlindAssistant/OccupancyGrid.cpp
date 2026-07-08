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
        float latX = obs.kinematics.lateralX;
        float depthZ = obs.kinematics.depthZ;

        if (depthZ > 4.0f) continue; // Ignore far objects

        if (std::fabs(latX) <= m_corridorHalfWidth) {
            status.centerOccupied = true;
            if (depthZ < status.closestCenterDepthMeters) {
                status.closestCenterDepthMeters = depthZ;
            }
        } else if (latX < -m_corridorHalfWidth && latX >= -1.6f) {
            status.leftOccupied = true;
        } else if (latX > m_corridorHalfWidth && latX <= 1.6f) {
            status.rightOccupied = true;
        }
    }

    // Decision Logic for Navigation Command
    if (status.centerOccupied) {
        if (status.closestCenterDepthMeters <= 1.4f) {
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
