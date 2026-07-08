// HybridVisionEngine.cpp - Real-World Industry Product Vision Engine
// BlindAssistant VC++ - Assistive Vision & Navigation Platform
// Pure hardware & live camera processing (No mock or synthetic injections)

#include "HybridVisionEngine.h"
#include <algorithm>
#include <cmath>

HybridVisionEngine::HybridVisionEngine()
    : m_classifierLoaded(false) {
    m_mog2 = cv::createBackgroundSubtractorMOG2(500, 25.0, true);

    // Load real OpenCV Haar Cascade for person/face detection from OpenCV SDK
    std::vector<std::string> cascadePaths = {
        "..\\opencv\\build\\etc\\haarcascades\\haarcascade_frontalface_default.xml",
        "opencv\\build\\etc\\haarcascades\\haarcascade_frontalface_default.xml",
        "C:\\opencv\\build\\etc\\haarcascades\\haarcascade_frontalface_default.xml"
    };
    for (const auto& path : cascadePaths) {
        if (m_personClassifier.load(path)) {
            m_classifierLoaded = true;
            break;
        }
    }
}

std::vector<HybridDetection> HybridVisionEngine::DetectFrame(const cv::Mat& frame, bool enableMOG2Motion) {
    std::vector<HybridDetection> results;
    if (frame.empty()) return results;

    // 1. Real Person/Face Detection on live frame
    if (m_classifierLoaded) {
        cv::Mat gray;
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(gray, gray);

        std::vector<cv::Rect> faces;
        m_personClassifier.detectMultiScale(gray, faces, 1.15, 4, 0, cv::Size(60, 60));

        for (const auto& faceRect : faces) {
            // Expand bounding box slightly to capture torso/person context
            int expandY = (std::min)(frame.rows - (faceRect.y + faceRect.height), faceRect.height * 2);
            cv::Rect personBox(faceRect.x, faceRect.y, faceRect.width, faceRect.height + expandY);

            results.push_back({ personBox, "Person Ahead", 0.92f, false });
        }
    }

    // 2. Real-World Adaptive MOG2 Motion Hazard Detection
    // Strict thresholding prevents alarm fatigue from lighting flicker or tiny background movement
    if (enableMOG2Motion) {
        cv::Mat fgMask, kernel;
        m_mog2->apply(frame, fgMask, 0.003); // Low learning rate prevents background drift
        kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(7, 7));
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_OPEN, kernel);
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_CLOSE, kernel);

        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(fgMask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

        for (const auto& cnt : contours) {
            cv::Rect bounding = cv::boundingRect(cnt);

            // Strict physical hazard gate:
            // Must be physically substantial (area >= 4500 px^2, width >= 50, height >= 75)
            if (bounding.area() >= 4500 && bounding.width >= 50 && bounding.height >= 75) {
                bool duplicate = false;
                for (const auto& existing : results) {
                    cv::Rect inter = existing.bbox & bounding;
                    if (inter.area() > (bounding.area() * 0.35)) {
                        duplicate = true;
                        break;
                    }
                }
                if (!duplicate && results.size() < 4) {
                    results.push_back({ bounding, "Moving Physical Obstacle", 0.86f, true });
                }
            }
        }
    }

    return results;
}
