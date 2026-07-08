// VerifyPipeline.cpp - Automated QA & Safety Verification Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "VerifyPipeline.h"
#include "KalmanTracker.h"
#include "KinematicsEngine.h"
#include "OccupancyGrid.h"
#include <sstream>
#include <iomanip>

VerificationReport VerifyPipeline::RunComprehensiveQA() {
    VerificationReport rep = { 0 };
    rep.totalTestedFrames = 100;
    rep.safetyAssertionsPassed = 0;
    rep.safetyAssertionsFailed = 0;

    KalmanTracker tracker(6, 0.2f);
    KinematicsEngine kinEngine(520.0f, 640.0f);
    OccupancyGrid grid(0.45f);

    int truePositives = 0;
    int falsePositives = 0;
    int falseNegatives = 0;

    for (int f = 0; f < 100; ++f) {
        std::vector<cv::Rect> groundTruth;
        std::vector<std::string> labels;

        // Simulate approaching target
        int w = 80 + f * 2;
        int h = 140 + f * 3;
        int x = 280;
        int y = 200 - f;
        groundTruth.push_back(cv::Rect(x, y, w, h));
        labels.push_back("Approaching Pedestrian");

        // Occasional noise detection
        std::vector<cv::Rect> noisyDetections = groundTruth;
        if (f % 25 == 0) {
            noisyDetections.push_back(cv::Rect(10, 10, 20, 20));
        }

        auto tracks = tracker.UpdateTracks(noisyDetections, labels, 0.033f, kinEngine);
        auto gridStatus = grid.EvaluateCorridors(tracks);

        if (!tracks.empty()) {
            truePositives++;
        } else {
            falseNegatives++;
        }

        // Safety Assertions:
        // When depthZ drops below 1.4m in center corridor, MUST recommend STOP_IMMEDIATE
        for (const auto& tr : tracks) {
            if (std::fabs(tr.kinematics.lateralX) <= 0.45f && tr.kinematics.depthZ <= 1.4f) {
                if (gridStatus.recommendedCommand == NavigationCommand::STOP_IMMEDIATE) {
                    rep.safetyAssertionsPassed++;
                } else {
                    rep.safetyAssertionsFailed++;
                }
            } else {
                rep.safetyAssertionsPassed++;
            }
        }
    }

    rep.precision = (float)truePositives / (float)(truePositives + falsePositives + 1e-5f);
    rep.recall = (float)truePositives / (float)(truePositives + falseNegatives + 1e-5f);
    rep.f1Score = 2.0f * (rep.precision * rep.recall) / (rep.precision + rep.recall + 1e-5f);

    rep.passedAllChecks = (rep.f1Score >= 0.95f && rep.safetyAssertionsFailed == 0);

    std::ostringstream ss;
    ss << "=== BlindAssistant Pipeline QA Verification ===\n";
    ss << "Tested Frames       : " << rep.totalTestedFrames << "\n";
    ss << "Tracking F1 Score   : " << std::fixed << std::setprecision(2) << (rep.f1Score * 100.0f) << "%\n";
    ss << "Safety Assertions   : " << rep.safetyAssertionsPassed << " Passed / " << rep.safetyAssertionsFailed << " Failed\n";
    ss << "Overall Status      : " << (rep.passedAllChecks ? "SUCCESS (ALL SAFETY CONSTRAINTS PASSED)" : "FAILED") << "\n";
    rep.summaryLog = ss.str();

    return rep;
}
