#pragma once

#include <algorithm>

struct WhizKalmanState2D {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    bool initialized = false;
};

class WhizLowDimKalman2D {
public:
    void reset() { m_state = {}; }

    const WhizKalmanState2D& state() const { return m_state; }

    void update(float mx, float my, float dtSeconds, float processNoise, float measureNoise, float initialCovariance) {
        dtSeconds = std::clamp(dtSeconds, 0.001f, 0.12f);
        processNoise = std::max(1e-4f, processNoise);
        measureNoise = std::max(1e-4f, measureNoise);
        initialCovariance = std::max(1e-4f, initialCovariance);
        if (!m_state.initialized) {
            m_state.x = mx;
            m_state.y = my;
            m_state.vx = 0.0f;
            m_state.vy = 0.0f;
            m_px = initialCovariance;
            m_py = initialCovariance;
            m_pvx = initialCovariance;
            m_pvy = initialCovariance;
            m_state.initialized = true;
            return;
        }

        // Predict
        m_state.x += m_state.vx * dtSeconds;
        m_state.y += m_state.vy * dtSeconds;
        m_px += processNoise;
        m_py += processNoise;
        m_pvx += processNoise * 0.1f;
        m_pvy += processNoise * 0.1f;

        // Update x
        {
            const float k = m_px / (m_px + measureNoise);
            const float innov = mx - m_state.x;
            m_state.x += k * innov;
            m_state.vx += (k * innov) / dtSeconds;
            m_px *= (1.0f - k);
        }
        // Update y
        {
            const float k = m_py / (m_py + measureNoise);
            const float innov = my - m_state.y;
            m_state.y += k * innov;
            m_state.vy += (k * innov) / dtSeconds;
            m_py *= (1.0f - k);
        }
    }

private:
    WhizKalmanState2D m_state{};
    float m_px = 10.0f;
    float m_py = 10.0f;
    float m_pvx = 10.0f;
    float m_pvy = 10.0f;
};

inline float WhizComputeDelayCompSeconds(float deltaMs, unsigned int queueDepth, int extraLatencyMs,
    float queueWeight, float deviceWeight, int maxCompensateMs) {
    const float queueMs = static_cast<float>(queueDepth) * std::max(0.0f, deltaMs) * std::max(0.0f, queueWeight);
    const float deviceMs = std::max(0, extraLatencyMs) * std::max(0.0f, deviceWeight);
    float total = std::max(0.0f, deltaMs) + queueMs + deviceMs;
    total = std::clamp(total, 0.0f, static_cast<float>(std::max(0, maxCompensateMs)));
    return total / 1000.0f;
}
