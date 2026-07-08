# DRDO BlindAssistant VC++: Global Real-World Assistive Navigation Platform

**BlindAssistant VC++** is an industry-grade, production-level native Visual C++ (C++17 / Win32 / OpenCV 4.12 / Windows SAPI 5) assistive computer vision and navigation platform engineered specifically for visually impaired individuals globally.

---

## 🌍 Real-World Industry Navigation Features

### 1. Exact Human Locomotion Step Calculation ($N = \lceil \Delta X / 0.45\text{m} \rceil$)
Instead of vague instructions like "Step right", the system calculates exact physical human locomotion steps needed to clear the obstacle's bounding span:
- *"Person approaching at 0.8 m/s. Take 2 steps Right."*
- *"Obstacle 2.3m ahead. Take 1 step Left."*

### 2. 4-Tier Approach Speed & Proximity Threat Matrix (`threatLevel`)
Monitors the approaching velocity ($V_{\text{approach}} = -V_Z$) of every tracked obstacle:
- **Level 4 (Critical Fast Approach)**: Fast approaching person ($>0.9\text{ m/s}$) or immediate proximity ($Z < 1.4\text{m}$). Triggers Sonar Acoustic Earcon and immediate `"EMERGENCY STOP!"` vocalization.
- **Level 3 (Dynamic Approaching Hazard)**: Approaching person ($>0.25\text{ m/s}$). Triggers exact step count guidance.
- **Level 2 (Static Path Obstruction)**: Stationary obstacle in walkway.
- **Level 1 (Routine / Clear)**: Corridor clear ahead.

### 3. Background Disturbance & Clutter Rejection
- Strict contrast thresholding (`m_mog2 = 128.0`) and physical solidity gates (`solidity >= 0.45`, `area >= 9000 px²`) eliminate ambient lighting flicker, wall shadows, and background disturbances.
- Automatically suppresses secondary clutter bounding boxes around high-confidence detected persons.

### 4. Zero-Latency Real-Time Voice Synchronization
- Enforces `SPF_PURGEBEFORESPEAK | SPF_ASYNC` across all navigation alerts so spoken guidance never lags behind real-time physical movement.

---

## 🚀 One-Click Launch

Run:
```
Launch-BlindAssistant.bat
```
or double-click `BlindAssistant.exe`.