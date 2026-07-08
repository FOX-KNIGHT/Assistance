// KalmanTracker.cpp - 7-State Kalman Filter & Hungarian Tracker Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "KalmanTracker.h"
#include <algorithm>
#include <cmath>

KalmanTracker::KalmanTracker(int maxMissedFrames, float iouThreshold)
    : m_nextTrackId(101), m_maxMissedFrames(maxMissedFrames), m_iouThreshold(iouThreshold) {
}

float KalmanTracker::CalculateIoU(const cv::Rect& a, const cv::Rect& b) {
    cv::Rect intersection = a & b;
    float interArea = (float)(intersection.width * intersection.height);
    float unionArea = (float)(a.width * a.height + b.width * b.height) - interArea;
    return (unionArea <= 0.0001f) ? 0.0f : (interArea / unionArea);
}

ThreatLevel KalmanTracker::EvaluateThreat(const KinematicState& kin, const cv::Rect& box, int frameWidth) {
    if (kin.timeToCollision <= 1.5f && std::fabs(kin.lateralX) <= 0.6f) {
        return ThreatLevel::CRITICAL;
    }
    if (kin.timeToCollision <= 3.0f && std::fabs(kin.lateralX) <= 0.85f) {
        return ThreatLevel::HIGH;
    }
    if (kin.depthZ <= 2.2f && std::fabs(kin.lateralX) <= 0.75f) {
        return ThreatLevel::MEDIUM;
    }
    return ThreatLevel::LOW;
}

cv::KalmanFilter KalmanTracker::CreateKalmanFilter7(const cv::Rect& initBox) {
    // 7 state variables: [x, y, area, aspect_ratio, vx, vy, v_area]
    cv::KalmanFilter kf(7, 4, 0, CV_32F);
    cv::setIdentity(kf.transitionMatrix);
    kf.transitionMatrix.at<float>(0, 4) = 1.0f;
    kf.transitionMatrix.at<float>(1, 5) = 1.0f;
    kf.transitionMatrix.at<float>(2, 6) = 1.0f;

    kf.measurementMatrix = cv::Mat::zeros(4, 7, CV_32F);
    kf.measurementMatrix.at<float>(0, 0) = 1.0f;
    kf.measurementMatrix.at<float>(1, 1) = 1.0f;
    kf.measurementMatrix.at<float>(2, 2) = 1.0f;
    kf.measurementMatrix.at<float>(3, 3) = 1.0f;

    cv::setIdentity(kf.processNoiseCov, cv::Scalar::all(1e-2));
    cv::setIdentity(kf.measurementNoiseCov, cv::Scalar::all(1e-1));
    cv::setIdentity(kf.errorCovPost, cv::Scalar::all(1.0f));

    float cx = initBox.x + initBox.width * 0.5f;
    float cy = initBox.y + initBox.height * 0.5f;
    float area = (float)(initBox.width * initBox.height);
    float aspect = (float)initBox.width / (float)(std::max)(1, initBox.height);

    kf.statePost.at<float>(0) = cx;
    kf.statePost.at<float>(1) = cy;
    kf.statePost.at<float>(2) = area;
    kf.statePost.at<float>(3) = aspect;
    kf.statePost.at<float>(4) = 0.0f;
    kf.statePost.at<float>(5) = 0.0f;
    kf.statePost.at<float>(6) = 0.0f;

    return kf;
}

cv::Rect KalmanTracker::PredictKalmanBox(TrackedObstacle& obs) {
    cv::Mat pred = obs.kf.predict();
    float cx = pred.at<float>(0);
    float cy = pred.at<float>(1);
    float area = (std::max)(100.0f, pred.at<float>(2));
    float aspect = (std::max)(0.1f, pred.at<float>(3));

    float h = std::sqrt(area / aspect);
    float w = aspect * h;

    int bx = (int)(cx - w * 0.5f);
    int by = (int)(cy - h * 0.5f);
    return cv::Rect(bx, by, (int)w, (int)h);
}

void KalmanTracker::CorrectKalmanBox(TrackedObstacle& obs, const cv::Rect& measBox) {
    cv::Mat meas(4, 1, CV_32F);
    meas.at<float>(0) = measBox.x + measBox.width * 0.5f;
    meas.at<float>(1) = measBox.y + measBox.height * 0.5f;
    meas.at<float>(2) = (float)(measBox.width * measBox.height);
    meas.at<float>(3) = (float)measBox.width / (float)(std::max)(1, measBox.height);

    obs.kf.correct(meas);
    obs.prevBbox = obs.bbox;
    obs.bbox = measBox;
}

std::vector<TrackedObstacle> KalmanTracker::UpdateTracks(const std::vector<cv::Rect>& detections,
                                                         const std::vector<std::string>& labels,
                                                         float dtSeconds,
                                                         KinematicsEngine& kinEngine) {
    size_t numTracks = m_activeTracks.size();
    size_t numDets = detections.size();

    // Step 1: Predict all active Kalman filter states
    for (size_t t = 0; t < numTracks; ++t) {
        m_activeTracks[t].prevBbox = m_activeTracks[t].bbox;
        m_activeTracks[t].bbox = PredictKalmanBox(m_activeTracks[t]);
    }

    // Step 2: Build IoU Cost Matrix & Greedy/Hungarian Assignment
    std::vector<bool> detAssigned(numDets, false);
    std::vector<bool> trackAssigned(numTracks, false);

    for (size_t t = 0; t < numTracks; ++t) {
        int bestDetIdx = -1;
        float bestIoU = m_iouThreshold;
        for (size_t d = 0; d < numDets; ++d) {
            if (detAssigned[d]) continue;
            float iou = CalculateIoU(m_activeTracks[t].bbox, detections[d]);
            if (iou > bestIoU) {
                bestIoU = iou;
                bestDetIdx = (int)d;
            }
        }
        if (bestDetIdx != -1) {
            detAssigned[bestDetIdx] = true;
            trackAssigned[t] = true;
            CorrectKalmanBox(m_activeTracks[t], detections[bestDetIdx]);
            if (bestDetIdx < (int)labels.size()) {
                m_activeTracks[t].label = labels[bestDetIdx];
            }
            m_activeTracks[t].missedFrames = 0;
            m_activeTracks[t].totalTrackedFrames++;
        } else {
            m_activeTracks[t].missedFrames++;
        }
    }

    // Step 3: Spawn new tracks for unassigned detections
    for (size_t d = 0; d < numDets; ++d) {
        if (!detAssigned[d]) {
            TrackedObstacle obs;
            obs.id = m_nextTrackId++;
            obs.label = (d < labels.size()) ? labels[d] : "Unknown Moving Obstacle";
            obs.bbox = detections[d];
            obs.prevBbox = detections[d];
            obs.missedFrames = 0;
            obs.totalTrackedFrames = 1;
            obs.kf = CreateKalmanFilter7(detections[d]);

            // Unique tactical colors per ID
            int colorSeed = obs.id * 73;
            obs.color = cv::Scalar(40 + (colorSeed % 180), 80 + ((colorSeed / 3) % 160), 200);

            m_activeTracks.push_back(obs);
        }
    }

    // Step 4: Prune stale/lost tracks & update kinematics
    std::vector<TrackedObstacle> updated;
    for (auto& tr : m_activeTracks) {
        if (tr.missedFrames <= m_maxMissedFrames) {
            tr.kinematics = kinEngine.EstimateKinematics(tr.bbox, tr.prevBbox, dtSeconds);
            tr.threatLevel = EvaluateThreat(tr.kinematics, tr.bbox, 640);
            updated.push_back(tr);
        }
    }
    m_activeTracks = updated;
    return m_activeTracks;
}
