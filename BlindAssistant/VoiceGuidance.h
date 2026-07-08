// VoiceGuidance.h - Windows SAPI 5 Audio Guidance Subsystem
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#pragma once
#include <windows.h>
#include <sapi.h>
#include <string>
#include <vector>
#include <mutex>

enum class AlertPriority {
    ROUTINE = 0,
    WARNING = 1,
    CRITICAL_EMERGENCY = 2
};

struct SpokenLogEntry {
    std::wstring message;
    AlertPriority priority;
    SYSTEMTIME timestamp;
};

class VoiceGuidance {
public:
    VoiceGuidance();
    ~VoiceGuidance();

    bool Initialize();
    void SpeakAlert(const std::wstring& message, AlertPriority priority = AlertPriority::ROUTINE);
    void PlaySonarWarning(float distanceMeters); // Real-world acoustic warning pulse before speech
    void SetSpeechRate(int wpm); // 120 to 300 WPM
    void SetMuted(bool muted);
    bool IsMuted() const;
    std::vector<SpokenLogEntry> GetRecentLogs(size_t maxCount = 10) const;

private:
    ISpVoice* m_pVoice;
    bool m_initialized;
    bool m_muted;
    int m_wpm;
    ULONGLONG m_lastSpeakTickCount;
    std::wstring m_lastSpokenMessage;
    AlertPriority m_lastPriority;
    mutable std::mutex m_mutex;
    std::vector<SpokenLogEntry> m_logHistory;
};
