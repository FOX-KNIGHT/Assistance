// VoiceGuidance.cpp - Windows SAPI 5 Audio Guidance Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "VoiceGuidance.h"
#include <algorithm>

VoiceGuidance::VoiceGuidance()
    : m_pVoice(nullptr), m_initialized(false), m_muted(false), m_wpm(160) {
}

VoiceGuidance::~VoiceGuidance() {
    if (m_pVoice) {
        m_pVoice->Release();
        m_pVoice = nullptr;
    }
    CoUninitialize();
}

bool VoiceGuidance::Initialize() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_initialized) return true;

    HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        return false;
    }

    hr = CoCreateInstance(CLSID_SpVoice, NULL, CLSCTX_ALL, IID_ISpVoice, (void**)&m_pVoice);
    if (SUCCEEDED(hr) && m_pVoice) {
        m_initialized = true;
        SetSpeechRate(190); // Default 190 WPM for crisp real-time blind navigation
        return true;
    }
    return false;
}

void VoiceGuidance::SpeakAlert(const std::wstring& message, AlertPriority priority) {
    std::lock_guard<std::mutex> lock(m_mutex);

    SpokenLogEntry entry;
    entry.message = message;
    entry.priority = priority;
    GetLocalTime(&entry.timestamp);
    m_logHistory.push_back(entry);
    if (m_logHistory.size() > 50) {
        m_logHistory.erase(m_logHistory.begin());
    }

    if (m_muted || !m_initialized || !m_pVoice) return;

    // Industry real-time sync: ALWAYS purge previous speech queue so alerts never lag behind real time
    DWORD flags = SPF_ASYNC | SPF_PURGEBEFORESPEAK;
    m_pVoice->Speak(message.c_str(), flags, NULL);
}

void VoiceGuidance::PlaySonarWarning(float distanceMeters) {
    if (m_muted || distanceMeters > 2.5f) return;
    // Acoustic Sonar Earcon: pitch scales inversely with distance
    // e.g. 2.0m -> ~1000Hz, 0.5m -> ~2200Hz
    DWORD freq = (DWORD)(1000.0f + ((std::max)(0.0f, 2.0f - distanceMeters) * 800.0f));
    DWORD dur = (distanceMeters < 1.0f) ? 120 : 60;
    Beep(freq, dur);
}

void VoiceGuidance::SetSpeechRate(int wpm) {
    m_wpm = (std::max)(120, (std::min)(300, wpm));
    if (m_initialized && m_pVoice) {
        // Map WPM [120..300] to SAPI rate [-4..+6]
        int sapiRate = (m_wpm - 160) / 20;
        sapiRate = (std::max)(-4, (std::min)(8, sapiRate));
        m_pVoice->SetRate(sapiRate);
    }
}

void VoiceGuidance::SetMuted(bool muted) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_muted = muted;
}

bool VoiceGuidance::IsMuted() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_muted;
}

std::vector<SpokenLogEntry> VoiceGuidance::GetRecentLogs(size_t maxCount) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    size_t count = (std::min)(maxCount, m_logHistory.size());
    return std::vector<SpokenLogEntry>(m_logHistory.end() - count, m_logHistory.end());
}
