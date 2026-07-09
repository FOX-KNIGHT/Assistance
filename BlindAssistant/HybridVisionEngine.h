// HybridVisionEngine.h - Hybrid YOLO Deep Learning + Adaptive MOG2 Motion Detector
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <opencv2/opencv.hpp>
#include <opencv2/dnn.hpp>
#include <vector>
#include <string>

struct HybridDetection {
    cv::Rect bbox;
    std::string label;
    float confidence;
    bool isUnknownHazard; // True if detected via MOG2 motion outside semantic vocabulary
};

class HybridVisionEngine {
public:
    HybridVisionEngine();

    std::vector<HybridDetection> DetectFrame(const cv::Mat& frame, bool enableMOG2Motion = true);

private:
    cv::Ptr<cv::BackgroundSubtractorMOG2> m_mog2;
    cv::CascadeClassifier m_personClassifier;
    cv::HOGDescriptor m_hogPeopleDetector;
    bool m_classifierLoaded;

    // Temporal Optical Flow & Floor Clearance tracking for precision wearable navigation
    cv::Mat m_prevGray;
    std::vector<cv::Point2f> m_prevPoints;
};
