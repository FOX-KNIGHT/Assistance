// KinematicsEngine.h - Monocular 3D Kinematics & Depth Estimation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <opencv2/opencv.hpp>
#include <string>

struct KinematicState {
    float depthZ;          // Distance ahead in meters
    float lateralX;        // Horizontal lateral offset in meters (- left, + right)
    float velocityX;       // Horizontal velocity m/s
    float velocityZ;       // Approach/receding velocity m/s (- is approaching)
    float timeToCollision; // Seconds until impact (< 0 or > 99.0 means safe)
    bool isCollisionHazard;// True if TTC < 2.5 seconds
};

class KinematicsEngine {
public:
    KinematicsEngine(float focalLengthPx = 520.0f, float frameWidth = 640.0f);

    KinematicState EstimateKinematics(const cv::Rect& currBox, const cv::Rect& prevBox, 
                                      float dtSeconds, float knownPhysicalHeightMeters = 1.7f);

    static std::string FormatTTC(float ttc);

private:
    float m_focalLengthPx;
    float m_frameCenterXPx;
};
