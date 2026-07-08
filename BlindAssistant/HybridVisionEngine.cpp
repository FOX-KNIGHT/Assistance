// HybridVisionEngine.cpp - Real-World Industry Product Vision Engine
// BlindAssistant VC++ - Assistive Vision & Navigation Platform
// Pure hardware & live camera processing (No mock or synthetic injections)

#include "HybridVisionEngine.h"
#include <algorithm>
#include <cmath>

HybridVisionEngine::HybridVisionEngine()
    : m_classifierLoaded(false) {
    // High industry contrast threshold (128.0) rejects ambient room shadows, wall breathing, and sensor noise
    m_mog2 = cv::createBackgroundSubtractorMOG2(500, 128.0, true);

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

    // Pre-process: Spatial Denoising to eliminate airborne particles, dust, and sensor grain
    cv::Mat denoised;
    cv::GaussianBlur(frame, denoised, cv::Size(9, 9), 2.0);

    // 1. Real Person/Face Detection on live frame
    if (m_classifierLoaded) {
        cv::Mat gray;
        cv::cvtColor(denoised, gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(gray, gray);

        std::vector<cv::Rect> faces;
        m_personClassifier.detectMultiScale(gray, faces, 1.18, 5, 0, cv::Size(70, 70));

        for (const auto& faceRect : faces) {
            int expandY = (std::min)(frame.rows - (faceRect.y + faceRect.height), faceRect.height * 2);
            cv::Rect personBox(faceRect.x, faceRect.y, faceRect.width, faceRect.height + expandY);
            results.push_back({ personBox, "Person Ahead", 0.95f, false });
        }
    }

    // 2. Real-World Adaptive MOG2 Motion Hazard Detection
    // Strict solidity & physical dimensions eliminate background wall/shelf disturbances
    if (enableMOG2Motion) {
        cv::Mat fgMask, kernel;
        m_mog2->apply(denoised, fgMask, 0.001); // Very low learning rate prevents room shadow flicker
        kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(11, 11));
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_OPEN, kernel);
        cv::morphologyEx(fgMask, fgMask, cv::MORPH_CLOSE, kernel);

        std::vector<std::vector<cv::Point>> contours;
        cv::findContours(fgMask, contours, cv::RETR_EXTERNAL, cv::CHAIN_APPROX_SIMPLE);

        for (const auto& cnt : contours) {
            double actualArea = cv::contourArea(cnt);
            cv::Rect bounding = cv::boundingRect(cnt);
            double solidity = actualArea / (std::max)(1, bounding.area());

            // Strict physical significance gate:
            // Must have high solidity (>=0.45), solid area >= 9000 px^2, width >= 100, height >= 130
            if (actualArea >= 9000.0 && bounding.area() >= 18000 && bounding.width >= 100 && bounding.height >= 130 && solidity >= 0.45) {
                bool duplicateOrShadow = false;
                for (const auto& existing : results) {
                    cv::Rect inter = existing.bbox & bounding;
                    // Suppress any motion blob that overlaps >15% with a detected person or existing box
                    int minArea = (std::min)(existing.bbox.area(), bounding.area());
                    if (inter.area() > (minArea * 0.15)) {
                        duplicateOrShadow = true;
                        break;
                    }
                }
                if (!duplicateOrShadow && results.size() < 3) {
                    std::string hazardLabel = "Dynamic Approaching Obstacle";
                    float conf = 0.89f;

                    int centerY = bounding.y + bounding.height / 2;
                    if (centerY > (frame.rows * 0.70)) {
                        hazardLabel = "Ground Trip Hazard (<1.3m)";
                        conf = 0.93f;
                    } else if (centerY < (frame.rows * 0.22)) {
                        hazardLabel = "Overhead Hazard (Head Risk)";
                        conf = 0.90f;
                    }

                    results.push_back({ bounding, hazardLabel, conf, true });
                }
            }
        }
    }

    return results;
}
