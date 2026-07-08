// BlindAssistant_VC.cpp - Single Unified Assistive Vision & Navigation Platform
// DRDO Computer Vision Project Pipeline - Real Industry Product Mode

#include <windows.h>
#include <commctrl.h>
#include <opencv2/opencv.hpp>
#include <string>
#include <vector>
#include <sstream>
#include <iomanip>

#include "VoiceGuidance.h"
#include "KinematicsEngine.h"
#include "KalmanTracker.h"
#include "OccupancyGrid.h"
#include "HybridVisionEngine.h"
#include "VerifyPipeline.h"

#pragma comment(lib, "comctl32.lib")

#define IDC_BTN_CAMERA_TOGGLE 801
#define IDC_BTN_CAMERA_SWITCH 802
#define IDC_BTN_MUTE          803
#define IDC_BTN_SPEECH_RATE   804
#define IDC_BTN_VERIFY        805
#define ID_TIMER_FRAME        901

static VoiceGuidance g_voice;
static KinematicsEngine g_kinematics(520.0f, 640.0f);
static KalmanTracker g_tracker(6, 0.22f);
static OccupancyGrid g_grid(0.45f);
static HybridVisionEngine g_vision;

static int g_cameraIndex = 0;
static bool g_cameraActive = true;
static cv::VideoCapture* g_pCapture = nullptr;
static cv::Mat g_currentFrame;
static std::vector<TrackedObstacle> g_activeTracks;
static CorridorZoneStatus g_currentStatus;
static std::wstring g_lastSpokenPrompt = L"";
static bool g_fastSpeechRate = false;

void EnsureCameraOpen(HWND hwnd) {
    if (!g_pCapture) {
        // Industry standard on Windows: use DirectShow backend (CAP_DSHOW) for zero-latency camera opening
        g_pCapture = new cv::VideoCapture(g_cameraIndex, cv::CAP_DSHOW);
        if (g_pCapture->isOpened()) {
            g_pCapture->set(cv::CAP_PROP_FRAME_WIDTH, 640);
            g_pCapture->set(cv::CAP_PROP_FRAME_HEIGHT, 480);
            g_cameraActive = true;
        } else {
            g_cameraActive = false;
        }
    }
}

void DrawMatToHDC(HDC hdc, const cv::Mat& mat, const RECT& targetRect) {
    if (mat.empty()) return;
    cv::Mat displayMat = mat;

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = displayMat.cols;
    bmi.bmiHeader.biHeight = -displayMat.rows;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;

    int dstW = targetRect.right - targetRect.left;
    int dstH = targetRect.bottom - targetRect.top;

    SetStretchBltMode(hdc, COLORONCOLOR);
    StretchDIBits(hdc, targetRect.left, targetRect.top, dstW, dstH,
        0, 0, displayMat.cols, displayMat.rows, displayMat.data, &bmi, DIB_RGB_COLORS, SRCCOPY);
}

void ProcessNextNavigationFrame(HWND hwnd) {
    if (g_cameraActive && g_pCapture && g_pCapture->isOpened()) {
        *g_pCapture >> g_currentFrame;
    }

    if (g_currentFrame.empty()) {
        // Fallback display if physical camera disconnected
        g_currentFrame = cv::Mat(480, 640, CV_8UC3, cv::Scalar(24, 28, 36));
        cv::putText(g_currentFrame, "SEARCHING FOR PHYSICAL WEBCAM FEED...", cv::Point(140, 240),
                    cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(160, 180, 200), 2);
    } else {
        auto rawDetections = g_vision.DetectFrame(g_currentFrame, true);

        std::vector<cv::Rect> bboxes;
        std::vector<std::string> labels;
        for (const auto& d : rawDetections) {
            bboxes.push_back(d.bbox);
            labels.push_back(d.label);
        }

        g_activeTracks = g_tracker.UpdateTracks(bboxes, labels, 0.033f, g_kinematics);
        g_currentStatus = g_grid.EvaluateCorridors(g_activeTracks);

        // Overlay Kalman Trajectory HUD onto live frame
        for (const auto& obs : g_activeTracks) {
            cv::rectangle(g_currentFrame, obs.bbox, obs.color, 3);

            // Draw predicted velocity arrow
            cv::Point center = obs.GetCenter();
            cv::Point predCenter(center.x + (int)(obs.kinematics.velocityX * 35.0f),
                                 center.y + (int)(obs.kinematics.velocityZ * -35.0f));
            cv::arrowedLine(g_currentFrame, center, predCenter, cv::Scalar(0, 255, 255), 2);

            std::ostringstream ss;
            ss << "#" << obs.id << " " << obs.label << " | Z:" << std::fixed << std::setprecision(1) << obs.kinematics.depthZ << "m";
            if (obs.kinematics.isCollisionHazard) {
                ss << " [TTC:" << KinematicsEngine::FormatTTC(obs.kinematics.timeToCollision) << "]";
            }

            std::string infoStr = ss.str();
            int baseLine = 0;
            cv::Size size = cv::getTextSize(infoStr, cv::FONT_HERSHEY_SIMPLEX, 0.55, 2, &baseLine);
            cv::rectangle(g_currentFrame, cv::Point(obs.bbox.x, (std::max)(0, obs.bbox.y - size.height - 10)),
                          cv::Point(obs.bbox.x + size.width + 6, obs.bbox.y), obs.color, -1);
            cv::putText(g_currentFrame, infoStr, cv::Point(obs.bbox.x + 3, obs.bbox.y - 5),
                        cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(0, 0, 0), 2);
        }

        // Trigger Acoustic Sonar Warning & Spatial SAPI Voice Alert
        float minDepth = 99.0f;
        for (const auto& obs : g_activeTracks) {
            if (obs.kinematics.depthZ < minDepth) {
                minDepth = obs.kinematics.depthZ;
            }
        }
        if (minDepth < 1.7f) {
            g_voice.PlaySonarWarning(minDepth);
        }

        AlertPriority prio = AlertPriority::ROUTINE;
        if (g_currentStatus.threatLevel == 4 || g_currentStatus.recommendedCommand == NavigationCommand::STOP_IMMEDIATE) {
            prio = AlertPriority::CRITICAL_EMERGENCY;
        } else if (g_currentStatus.threatLevel >= 3 || g_currentStatus.recommendedCommand != NavigationCommand::CLEAR_CORRIDOR) {
            prio = AlertPriority::WARNING;
        }
        g_voice.SpeakAlert(g_currentStatus.voicePrompt, prio);
        g_lastSpokenPrompt = g_currentStatus.voicePrompt;
    }

    InvalidateRect(hwnd, NULL, TRUE);
}

void DrawCyberCockpitHUD(HDC hdc, const RECT& r) {
    SetBkMode(hdc, TRANSPARENT);

    // 1. Draw Radar Navigation Corridor Gauge (Top Right Panel)
    RECT radarBox = { 670, 60, r.right - 20, 230 };
    HBRUSH panelBrush = CreateSolidBrush(RGB(22, 27, 35));
    FillRect(hdc, &radarBox, panelBrush);

    HPEN borderPen = CreatePen(PS_SOLID, 2, RGB(60, 85, 115));
    HPEN oldPen = (HPEN)SelectObject(hdc, borderPen);
    Rectangle(hdc, radarBox.left, radarBox.top, radarBox.right, radarBox.bottom);

    SetTextColor(hdc, RGB(220, 240, 255));
    TextOutW(hdc, radarBox.left + 15, radarBox.top + 12, L"EGOCENTRIC CORRIDOR RADAR HUD", 29);

    // Left Corridor
    COLORREF leftColor = g_currentStatus.leftOccupied ? RGB(220, 70, 70) : RGB(40, 180, 80);
    HBRUSH bLeft = CreateSolidBrush(leftColor);
    RECT rL = { radarBox.left + 20, radarBox.top + 45, radarBox.left + 105, radarBox.top + 95 };
    FillRect(hdc, &rL, bLeft);
    DeleteObject(bLeft);
    TextOutW(hdc, rL.left + 15, rL.top + 15, g_currentStatus.leftOccupied ? L"LEFT OCC" : L"LEFT CLR", 8);

    // Center Corridor
    COLORREF centerColor = g_currentStatus.centerOccupied ? RGB(240, 50, 50) : RGB(40, 180, 80);
    HBRUSH bCenter = CreateSolidBrush(centerColor);
    RECT rC = { radarBox.left + 115, radarBox.top + 45, radarBox.left + 225, radarBox.top + 95 };
    FillRect(hdc, &rC, bCenter);
    DeleteObject(bCenter);
    TextOutW(hdc, rC.left + 15, rC.top + 15, g_currentStatus.centerOccupied ? L"CTR HAZ!" : L"CTR SAFE", 8);

    // Right Corridor
    COLORREF rightColor = g_currentStatus.rightOccupied ? RGB(220, 70, 70) : RGB(40, 180, 80);
    HBRUSH bRight = CreateSolidBrush(rightColor);
    RECT rR = { radarBox.left + 235, radarBox.top + 45, radarBox.left + 320, radarBox.top + 95 };
    FillRect(hdc, &rR, bRight);
    DeleteObject(bRight);
    TextOutW(hdc, rR.left + 12, rR.top + 15, g_currentStatus.rightOccupied ? L"RIGHT OCC" : L"RIGHT CLR", 9);

    // Recommended Evasion Command Badge (Displays Exact Step Count & Threat Level)
    COLORREF cmdColor = RGB(40, 160, 220);
    std::wstring cmdText = L"NAVIGATE: CLEAR CORRIDOR (LVL 1)";
    if (g_currentStatus.recommendedCommand == NavigationCommand::STOP_IMMEDIATE) {
        cmdColor = RGB(220, 40, 40);
        cmdText = L"THREAT LVL " + std::to_wstring(g_currentStatus.threatLevel) + L": STOP IMMEDIATELY!";
    } else if (g_currentStatus.recommendedCommand == NavigationCommand::MOVE_RIGHT) {
        cmdColor = RGB(240, 160, 40);
        cmdText = L"TAKE " + std::to_wstring(g_currentStatus.recommendedSteps) + L" STEP(S) RIGHT (LVL " + std::to_wstring(g_currentStatus.threatLevel) + L")";
    } else if (g_currentStatus.recommendedCommand == NavigationCommand::MOVE_LEFT) {
        cmdColor = RGB(240, 160, 40);
        cmdText = L"TAKE " + std::to_wstring(g_currentStatus.recommendedSteps) + L" STEP(S) LEFT (LVL " + std::to_wstring(g_currentStatus.threatLevel) + L")";
    }

    HBRUSH bCmd = CreateSolidBrush(cmdColor);
    RECT rCmd = { radarBox.left + 20, radarBox.top + 110, radarBox.right - 20, radarBox.top + 150 };
    FillRect(hdc, &rCmd, bCmd);
    DeleteObject(bCmd);

    SetTextColor(hdc, RGB(255, 255, 255));
    TextOutW(hdc, rCmd.left + 15, rCmd.top + 12, cmdText.c_str(), (int)cmdText.length());

    // 2. Draw Real-Time Telemetry JSON & Voice Logs (Bottom Panel)
    RECT logBox = { 20, 560, r.right - 20, r.bottom - 15 };
    FillRect(hdc, &logBox, panelBrush);
    Rectangle(hdc, logBox.left, logBox.top, logBox.right, logBox.bottom);

    SetTextColor(hdc, RGB(180, 240, 180));
    std::wstring telemetryStr = L"REAL-TIME VOICE GUIDANCE SAPI LOG: '" + g_lastSpokenPrompt + L"' | TRACKED HAZARDS: " + std::to_wstring(g_activeTracks.size());
    TextOutW(hdc, logBox.left + 15, logBox.top + 15, telemetryStr.c_str(), (int)telemetryStr.length());

    DeleteObject(panelBrush);
    SelectObject(hdc, oldPen);
    DeleteObject(borderPen);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE:
    {
        g_voice.Initialize();
        EnsureCameraOpen(hwnd);

        CreateWindowW(L"STATIC", L"DRDO BlindAssistant VC++ - Real Industry Product Assistive Vision & Navigation Platform",
            WS_VISIBLE | WS_CHILD, 20, 15, 760, 24, hwnd, NULL, NULL, NULL);

        // Product Hardware Controls
        int btnX = 670, btnY = 255, btnW = 340, btnH = 42;
        CreateWindowW(L"BUTTON", L"Start / Restart Live Camera Feed", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            btnX, btnY, btnW, btnH, hwnd, (HMENU)IDC_BTN_CAMERA_TOGGLE, NULL, NULL);
        CreateWindowW(L"BUTTON", L"Switch Hardware Camera (Cam 0 / Cam 1)", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            btnX, btnY + 50, btnW, btnH, hwnd, (HMENU)IDC_BTN_CAMERA_SWITCH, NULL, NULL);
        CreateWindowW(L"BUTTON", L"Toggle SAPI Voice Alerts (Mute/Unmute)", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            btnX, btnY + 100, btnW, btnH, hwnd, (HMENU)IDC_BTN_MUTE, NULL, NULL);
        CreateWindowW(L"BUTTON", L"Speech Rate: Normal (160 WPM)", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            btnX, btnY + 150, btnW, btnH, hwnd, (HMENU)IDC_BTN_SPEECH_RATE, NULL, NULL);
        CreateWindowW(L"BUTTON", L"Run Hardware & QA Verification Suite", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
            btnX, btnY + 200, btnW, btnH, hwnd, (HMENU)IDC_BTN_VERIFY, NULL, NULL);

        SetTimer(hwnd, ID_TIMER_FRAME, 33, NULL); // ~30 FPS vision update tick
        break;
    }
    case WM_COMMAND:
    {
        int id = LOWORD(wParam);
        if (id == IDC_BTN_CAMERA_TOGGLE) {
            if (g_pCapture) {
                g_pCapture->release();
                delete g_pCapture;
                g_pCapture = nullptr;
            }
            EnsureCameraOpen(hwnd);
            if (g_cameraActive) {
                g_voice.SpeakAlert(L"Live camera feed active.");
            } else {
                MessageBoxW(hwnd, L"Could not connect to physical webcam.", L"BlindAssistant - Camera Notice", MB_OK | MB_ICONWARNING);
            }
        } else if (id == IDC_BTN_CAMERA_SWITCH) {
            g_cameraIndex = (g_cameraIndex == 0) ? 1 : 0;
            if (g_pCapture) {
                g_pCapture->release();
                delete g_pCapture;
                g_pCapture = nullptr;
            }
            EnsureCameraOpen(hwnd);
            std::wstringstream ss;
            ss << L"Switched to Camera Index " << g_cameraIndex;
            g_voice.SpeakAlert(ss.str());
        } else if (id == IDC_BTN_MUTE) {
            bool current = g_voice.IsMuted();
            g_voice.SetMuted(!current);
            SetWindowTextW((HWND)lParam, !current ? L"Audio Muted (Click to Unmute)" : L"Toggle SAPI Voice Alerts (Mute/Unmute)");
        } else if (id == IDC_BTN_SPEECH_RATE) {
            g_fastSpeechRate = !g_fastSpeechRate;
            g_voice.SetSpeechRate(g_fastSpeechRate ? 220 : 160);
            SetWindowTextW((HWND)lParam, g_fastSpeechRate ? L"Speech Rate: Fast (220 WPM)" : L"Speech Rate: Normal (160 WPM)");
            g_voice.SpeakAlert(g_fastSpeechRate ? L"Fast speech mode." : L"Normal speech mode.");
        } else if (id == IDC_BTN_VERIFY) {
            auto report = VerifyPipeline::RunComprehensiveQA();
            MessageBoxA(hwnd, report.summaryLog.c_str(), "BlindAssistant - Automated Hardware & QA Verification",
                MB_OK | (report.passedAllChecks ? MB_ICONINFORMATION : MB_ICONWARNING));
        }
        break;
    }
    case WM_KEYDOWN:
    {
        // Universal Hardware Keyboard Hotkeys for Visually Impaired Users
        if (wParam == VK_SPACE) {
            std::wstringstream ss;
            ss << L"Status check: " << g_currentStatus.voicePrompt << L" Active hazards: " << g_activeTracks.size();
            g_voice.SpeakAlert(ss.str(), AlertPriority::WARNING);
        } else if (wParam == 'M') {
            bool current = g_voice.IsMuted();
            g_voice.SetMuted(!current);
            g_voice.SpeakAlert(!current ? L"Audio Muted" : L"Audio Unmuted");
        } else if (wParam == 'R') {
            g_fastSpeechRate = !g_fastSpeechRate;
            g_voice.SetSpeechRate(g_fastSpeechRate ? 220 : 160);
            g_voice.SpeakAlert(g_fastSpeechRate ? L"Fast speech mode" : L"Normal speech mode");
        } else if (wParam == 'C') {
            PostMessage(hwnd, WM_COMMAND, IDC_BTN_CAMERA_SWITCH, 0);
        }
        break;
    }
    case WM_TIMER:
    {
        if (wParam == ID_TIMER_FRAME) {
            ProcessNextNavigationFrame(hwnd);
        }
        break;
    }
    case WM_PAINT:
    {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT r;
        GetClientRect(hwnd, &r);

        HBRUSH bgBrush = CreateSolidBrush(RGB(14, 18, 24));
        FillRect(hdc, &r, bgBrush);
        DeleteObject(bgBrush);

        RECT videoRect = { 20, 60, 640, 540 };
        DrawMatToHDC(hdc, g_currentFrame, videoRect);
        DrawCyberCockpitHUD(hdc, r);

        EndPaint(hwnd, &ps);
        break;
    }
    case WM_DESTROY:
        KillTimer(hwnd, ID_TIMER_FRAME);
        if (g_pCapture) {
            g_pCapture->release();
            delete g_pCapture;
            g_pCapture = nullptr;
        }
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    return 0;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    std::wstring cmdLine(lpCmdLine);
    if (cmdLine.find(L"--verify") != std::wstring::npos) {
        auto report = VerifyPipeline::RunComprehensiveQA();
        OutputDebugStringA(report.summaryLog.c_str());
        AttachConsole(ATTACH_PARENT_PROCESS);
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (hOut && hOut != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteConsoleA(hOut, "\n", 1, &written, NULL);
            WriteConsoleA(hOut, report.summaryLog.c_str(), (DWORD)report.summaryLog.length(), &written, NULL);
        }
        return report.passedAllChecks ? 0 : 1;
    }

    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icex);

    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"BlindAssistantClass";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowW(L"BlindAssistantClass", L"DRDO BlindAssistant VC++ - Real Industry Product Assistive Vision & Navigation Platform",
        WS_OVERLAPPEDWINDOW, 80, 40, 1040, 680, NULL, NULL, hInstance, NULL);

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
