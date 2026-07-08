// KalmanTracker.h - 7-State Kalman Filter & Hungarian Zero-ID-Switch Tracker
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <opencv2/opencv.hpp>
#include <opencv2/video/tracking.hpp>
#include "KinematicsEngine.h"
#include <vector>
#include <string>

enum class ThreatLevel {
    LOW = 0,
    MEDIUM = 1,
    HIGH = 2,
    CRITICAL = 3
};

struct TrackedObstacle {
    int id;
    std::string label;
    cv::Rect bbox;
    cv::Rect prevBbox;
    cv::Scalar color;
    KinematicState kinematics;
    ThreatLevel threatLevel;
    int missedFrames;
    int totalTrackedFrames;
    cv::KalmanFilter kf;

    cv::Point GetCenter() const {
        return cv::Point(bbox.x + bbox.width / 2, bbox.y + bbox.height / 2);
    }
};

class KalmanTracker {
public:
    KalmanTracker(int maxMissedFrames = 6, float iouThreshold = 0.25f);

    std::vector<TrackedObstacle> UpdateTracks(const std::vector<cv::Rect>& detections,
                                              const std::vector<std::string>& labels,
                                              float dtSeconds,
                                              KinematicsEngine& kinEngine);

    static float CalculateIoU(const cv::Rect& a, const cv::Rect& b);
    static ThreatLevel EvaluateThreat(const KinematicState& kin, const cv::Rect& box, int frameWidth);

private:
    cv::KalmanFilter CreateKalmanFilter7(const cv::Rect& initBox);
    cv::Rect PredictKalmanBox(TrackedObstacle& obs);
    void CorrectKalmanBox(TrackedObstacle& obs, const cv::Rect& measBox);

    int m_nextTrackId;
    int m_maxMissedFrames;
    float m_iouThreshold;
    std::vector<TrackedObstacle> m_activeTracks;
};
