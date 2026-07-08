// OccupancyGrid.h - Egocentric Spatial Occupancy Grid & Safe Path Guidance
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <vector>
#include <string>
#include "KalmanTracker.h"

enum class NavigationCommand {
    CLEAR_CORRIDOR = 0,
    MOVE_LEFT = 1,
    MOVE_RIGHT = 2,
    STOP_IMMEDIATE = 3,
    CAUTION_SLOW = 4
};

struct CorridorZoneStatus {
    bool leftOccupied;
    bool centerOccupied;
    bool rightOccupied;
    float closestCenterDepthMeters;
    NavigationCommand recommendedCommand;
    std::wstring voicePrompt;
};

class OccupancyGrid {
public:
    OccupancyGrid(float corridorHalfWidth = 0.45f);

    CorridorZoneStatus EvaluateCorridors(const std::vector<TrackedObstacle>& obstacles);

    static std::wstring CommandToVoiceString(NavigationCommand cmd, float closestDepth);

private:
    float m_corridorHalfWidth;
};
