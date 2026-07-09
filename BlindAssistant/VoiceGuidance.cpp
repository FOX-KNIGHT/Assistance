// VoiceGuidance.cpp - Windows SAPI 5 Audio Guidance Implementation
// BlindAssistant VC++ - Assistive Vision & Navigation Platform

#include "VoiceGuidance.h"
#include <algorithm>

VoiceGuidance::VoiceGuidance()
    : m_pVoice(nullptr), m_initialized(false), m_muted(false), m_wpm(160),
      m_lastSpeakTickCount(0), m_lastPriority(AlertPriority::ROUTINE) {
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
        SetSpeechRate(185); // Natural responsive pace for blind users
        return true;
    }
    return false;
}

void VoiceGuidance::SpeakAlert(const std::wstring& message, AlertPriority priority) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (m_muted || !m_initialized || !m_pVoice || message.empty()) return;

    ULONGLONG now = GetTickCount64();

    // Intelligent Human-Like Speech Gating:
    // 1. Never repeatedly nag "Corridor clear ahead." once already spoken
    if (message == L"Corridor clear ahead." && m_lastSpokenMessage == L"Corridor clear ahead.") {
        if ((now - m_lastSpeakTickCount) < 20000) { // Only remind once every 20 seconds if still clear
            return;
        }
    }

    // 2. Extract core semantic instruction (first sentence up to '.' or first 18 chars)
    size_t dotPos = message.find(L'.');
    std::wstring coreInstruction = (dotPos != std::wstring::npos) ? message.substr(0, dotPos) : message;
    size_t lastDotPos = m_lastSpokenMessage.find(L'.');
    std::wstring lastCoreInstruction = (lastDotPos != std::wstring::npos) ? m_lastSpokenMessage.substr(0, lastDotPos) : m_lastSpokenMessage;

    // 3. If the core instruction is identical (e.g. "Take 2 steps Right"), don't nag every 2 seconds!
    // Require 10 seconds before reminding the user of the exact same evasion instruction.
    ULONGLONG requiredCooldownMs = 3800;
    if (priority == AlertPriority::CRITICAL_EMERGENCY) {
        requiredCooldownMs = 2200; // Emergency alert calm interval
    } else if (coreInstruction == lastCoreInstruction && !coreInstruction.empty()) {
        requiredCooldownMs = 10000; // 10-second calm window for same instruction
    } else if (priority == AlertPriority::WARNING) {
        requiredCooldownMs = 2800; // New warning state change
    }

    // Check if SAPI is currently in the middle of speaking a sentence
    SPVOICESTATUS status;
    bool isSpeaking = false;
    if (SUCCEEDED(m_pVoice->GetStatus(&status, NULL))) {
        isSpeaking = (status.dwRunningState == SPRS_IS_SPEAKING);
    }

    // If currently speaking a sentence, DO NOT interrupt it unless this is a Level 4 EMERGENCY
    if (isSpeaking && priority != AlertPriority::CRITICAL_EMERGENCY) {
        return;
    }

    // If calm interval has not elapsed and it's not a higher emergency priority, stay silent
    if ((now - m_lastSpeakTickCount) < requiredCooldownMs && priority <= m_lastPriority) {
        return;
    }

    SpokenLogEntry entry;
    entry.message = message;
    entry.priority = priority;
    GetLocalTime(&entry.timestamp);
    m_logHistory.push_back(entry);
    if (m_logHistory.size() > 50) {
        m_logHistory.erase(m_logHistory.begin());
    }

    // Only purge SAPI queue immediately if this is an emergency preemption
    DWORD flags = SPF_ASYNC;
    if (priority == AlertPriority::CRITICAL_EMERGENCY) {
        flags |= SPF_PURGEBEFORESPEAK;
    }

    m_pVoice->Speak(message.c_str(), flags, NULL);
    m_lastSpeakTickCount = now;
    m_lastSpokenMessage = message;
    m_lastPriority = priority;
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
