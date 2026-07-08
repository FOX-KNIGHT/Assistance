// VerifyPipeline.h - Automated Tracking & Corridor Safety QA Verifier
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <string>
#include <vector>

struct VerificationReport {
    bool passedAllChecks;
    int totalTestedFrames;
    float precision;
    float recall;
    float f1Score;
    int safetyAssertionsPassed;
    int safetyAssertionsFailed;
    std::string summaryLog;
};

class VerifyPipeline {
public:
    static VerificationReport RunComprehensiveQA();
};
