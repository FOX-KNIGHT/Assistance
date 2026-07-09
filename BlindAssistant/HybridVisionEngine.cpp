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

    // Initialize OpenCV HOG Full-Body Pedestrian Detector for medium & long-range detection
    m_hogPeopleDetector.setSVMDetector(cv::HOGDescriptor::getDefaultPeopleDetector());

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

    // Pre-process: Light Gaussian smoothing (3x3) keeps distant human edges crisp while reducing grain
    cv::Mat denoised;
    cv::GaussianBlur(frame, denoised, cv::Size(3, 3), 0.8);

    std::vector<HybridDetection> rawDetections;

    // 1A. HOG Full-Body / Pedestrian Detection (High SVM weight threshold >=1.35 rejects smartphones & furniture)
    std::vector<cv::Rect> pedestrians;
    std::vector<double> weights;
    m_hogPeopleDetector.detectMultiScale(denoised, pedestrians, weights, 0.45, cv::Size(8, 8), cv::Size(32, 32), 1.08, 3, false);
    for (size_t i = 0; i < pedestrians.size(); ++i) {
        // Industry SVM confidence threshold (>=1.35) ensures only true humans are labeled "Person Ahead"
        if (weights[i] >= 1.35 && pedestrians[i].height >= (pedestrians[i].width * 1.25f) && pedestrians[i].width >= 50) {
            rawDetections.push_back({ pedestrians[i], "Person Ahead", (float)weights[i], false });
        }
    }

    // 1B. Multi-Scale Face Detection (Strict minNeighbors=12 & minSize=55x55 eliminates phone camera lenses)
    if (m_classifierLoaded) {
        cv::Mat gray;
        cv::cvtColor(denoised, gray, cv::COLOR_BGR2GRAY);
        cv::equalizeHist(gray, gray);

        std::vector<cv::Rect> faces;
        m_personClassifier.detectMultiScale(gray, faces, 1.15, 12, 0, cv::Size(55, 55));

        for (const auto& faceRect : faces) {
            int expandY = (std::min)(frame.rows - (faceRect.y + faceRect.height), faceRect.height * 2);
            cv::Rect personBox(faceRect.x, faceRect.y, faceRect.width, faceRect.height + expandY);
            rawDetections.push_back({ personBox, "Person Ahead", 0.96f, false });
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
            // Must have high solidity (>=0.48), solid area >= 14000 px^2, width >= 120, height >= 140
            // Ignore upper ceiling region (y < 25% of frame) to eliminate ceiling fans, lights, and air particles
            if (bounding.y >= (frame.rows * 0.25) && actualArea >= 14000.0 && bounding.area() >= 25000 && bounding.width >= 120 && bounding.height >= 140 && solidity >= 0.48) {
                rawDetections.push_back({ bounding, "Dynamic Approaching Obstacle", 0.89f, true });
            }
        }
    }

    // 3. Industry Non-Maximum Suppression (NMS) & Containment Deduplication
    // Eliminates duplicate boxes (#193 & #194) and merges overlapping detections into single clean boxes
    for (const auto& det : rawDetections) {
        bool isDuplicate = false;
        for (auto& existing : results) {
            cv::Rect inter = det.bbox & existing.bbox;
            if (inter.area() <= 0) continue;

            float iou = (float)inter.area() / (float)(std::max)(1, det.bbox.area() + existing.bbox.area() - inter.area());
            float containmentDet = (float)inter.area() / (float)(std::max)(1, det.bbox.area());
            float containmentExisting = (float)inter.area() / (float)(std::max)(1, existing.bbox.area());

            // Merge if overlap > 25% or one box is inside another (> 55% containment)
            if (iou > 0.25f || containmentDet > 0.55f || containmentExisting > 0.55f) {
                isDuplicate = true;
                // Keep larger bounding box covering the full person
                if (det.bbox.area() > existing.bbox.area()) {
                    existing.bbox = det.bbox;
                    existing.confidence = (std::max)(existing.confidence, det.confidence);
                    existing.label = det.label;
                }
                break;
            }
        }
        if (!isDuplicate) {
            results.push_back(det);
        }
    }

    return results;
}
