#include "WhizKid.h"
#include "WhizKid.Kalman.h"
#include "WhizKid.DynamicThresholdPID.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <cmath>
#include <deque>
#include <limits>
#include <mutex>
#include <thread>

namespace {


inline bool wkKeyDown(int vkey) {
    if (vkey == 0) return true;
    return (GetAsyncKeyState(vkey) & 0x8000) != 0;
}

inline float wkClamp(float v, float lo, float hi) {
    return std::max(lo, std::min(hi, v));
}

inline float wkApplyLocationOffset(const WhizTargetBox& box, float locationRatio) {
    // 约定：0=顶部，1=底部。与类别页“锁定范围”语义保持一致。
    return box.y + box.h * locationRatio;
}

/// 积分分离 PID 轴控制器；X/Y 各一实例，参数来自 WhizOpenSourcePidConfig
struct WhizOpenSourcePidAxisController {
    void applyParams(float kp, float ki, float kd, const WhizOpenSourcePidConfig& c) {
        m_kp = kp;
        m_ki = ki;
        m_kd = kd;
        m_outputLimit = std::max(1.0f, c.outputLimit);
        m_integralLimit = std::max(1e-4f, c.integralLimit);
        m_dead_zone = std::max(0.0f, c.deadZone);
        m_integralDeadzone = std::max(0.0f, c.integralDeadzone);
        m_igThresh = std::max(1e-3f, c.integralGainThreshold);
        m_igRate = std::clamp(c.integralGainRate, 1e-6f, 1.0f);
    }

    void reset() {
        integral = 0.0f;
        lastError = 0.0f;
        integral_gain = 0.0f;
    }

    float calculate(float error) {
        if (std::fabs(error) < m_dead_zone) error = 0.0f;
        const float kpTerm = m_kp * error;
        if (adjust_integral(static_cast<double>(error), static_cast<double>(lastError))) {
            integral += error;
            integral = std::clamp(integral, -m_integralLimit, m_integralLimit);
        } else {
            integral = 0.0f;
        }
        const float kiTerm = (std::fabs(integral) > m_integralDeadzone) ? m_ki * integral : 0.0f;
        const float kdTerm = m_kd * (error - lastError);
        float output = kpTerm + kiTerm + kdTerm;
        output = std::clamp(output, -m_outputLimit, m_outputLimit);
        lastError = error;
        return output;
    }

private:
    float adjust_integral(double error, double last_error) {
        const double error_derivative = std::abs(error - last_error);
        if (std::abs(error) < static_cast<double>(m_igThresh)) {
            double adapt_rate = static_cast<double>(m_igRate) *
                (1.0 - error_derivative / (static_cast<double>(m_igThresh) * 2.0));
            adapt_rate = (adapt_rate < 0.0) ? 0.0
                                            : ((adapt_rate > static_cast<double>(m_igRate)) ? static_cast<double>(m_igRate)
                                                                                            : adapt_rate);
            integral_gain = static_cast<float>((static_cast<double>(integral_gain) + adapt_rate > 1.0)
                ? 1.0
                : static_cast<double>(integral_gain) + adapt_rate);
        } else {
            const double decay = 0.1 + 0.9 * std::tanh(std::abs(error) / (static_cast<double>(m_igThresh) * 2.0));
            integral_gain = static_cast<float>(static_cast<double>(integral_gain) * (1.0 - 0.05 * decay));
        }
        integral_gain = (integral_gain < 0.0f) ? 0.0f : ((integral_gain > 1.0f) ? 1.0f : integral_gain);
        return integral_gain;
    }

    float m_kp = 0.1f;
    float m_ki = 0.01f;
    float m_kd = 0.05f;
    float m_outputLimit = 10.0f;
    float m_integralLimit = 100.0f;
    float m_dead_zone = 0.3f;
    float m_integralDeadzone = 1.0f;
    float m_igThresh = 50.0f;
    float m_igRate = 0.015f;
    float integral_gain = 0.0f;
    float integral = 0.0f;
    float lastError = 0.0f;
};

class WhizComplexPidAxisController {
public:
    void reset() {
        m_integral = 0.0f;
        m_prevError = 0.0f;
        m_elapsedMs = 0.0f;
    }

    float compute(float error, float dtMs, float absDistance, float maxDistance, const WhizComplexPidAxisConfig& cfg, float maxOut) {
        const float safeDtMs = std::clamp(dtMs, 4.0f, 120.0f);
        const float dtSec = safeDtMs / 1000.0f;
        // 仅时间动态模式需要累积用时；距离动态下不累计，避免无意义增长。
        if (cfg.timeDynamic)
            m_elapsedMs += safeDtMs;

        const float normDist = (maxDistance > 1e-3f)
            ? wkClamp(absDistance / maxDistance, 0.0f, 1.0f)
            : 0.0f;

        float blend = 0.0f;
        if (cfg.timeDynamic) {
            const float t = static_cast<float>(std::max(1, cfg.dynamicTimeMs));
            blend = wkClamp(m_elapsedMs / t, 0.0f, 1.0f);
        } else {
            // P>0：blend = 1 - norm^P（近中心 norm 小 → Kp 趋近 Kpmax）。P<=0 时退化为线性 1-norm，避免 pow 退化成全 Kpmin。
            const float p = cfg.curveP;
            if (p <= 0.0f)
                blend = 1.0f - normDist;
            else
                blend = 1.0f - std::pow(normDist, p);
        }

        const float kpMin = std::max(0.0f, cfg.kpMin);
        const float kpMax = std::max(kpMin, cfg.kpMax);
        const float kp = kpMin + (kpMax - kpMin) * blend;
        m_integral += error * dtSec;
        const float iCap = std::max(0.0f, cfg.iMax);
        m_integral = wkClamp(m_integral, -iCap, iCap);
        const float rawDeriv = (error - m_prevError) / dtSec;
        const float derivative = wkClamp(rawDeriv, -2000.0f, 2000.0f);
        m_prevError = error;
        const float out = kp * error + std::max(0.0f, cfg.ki) * m_integral + std::max(0.0f, cfg.kd) * derivative;
        return wkClamp(out, -std::max(1.0f, maxOut), std::max(1.0f, maxOut));
    }

private:
    float m_integral = 0.0f;
    float m_prevError = 0.0f;
    float m_elapsedMs = 0.0f;
};

class WhizAlgorithm {
public:
    void pid(float& input, float kp, float ki, float kd) {
        float deviation = input - m_targetAmount;
        m_p = deviation * kp;
        m_i = (m_i + deviation) * ki;
        m_d = (deviation - m_lastDeviation) * kd;
        m_i = wkClamp(m_i, -50.0f, 50.0f);
        input = m_p + m_i + m_d;
        m_lastDeviation = deviation;
    }

    void adaptive(float& input, float kp, float ki, float kd, float adaptiveStrength, float velocityGain) {
        float currentVelocity = input - m_lastInput;
        m_velocity = 0.3f * currentVelocity + 0.7f * m_velocity;
        m_lastInput = input;

        float absError = std::fabs(input);
        float errorNorm = absError / 100.0f;
        float adaptiveFactor = 1.0f + adaptiveStrength * (2.0f / (1.0f + std::exp(-errorNorm * 3.0f)) - 1.0f);
        adaptiveFactor = wkClamp(adaptiveFactor, 0.3f, 2.5f);

        float adaptiveKp = kp * adaptiveFactor;
        float adaptiveKd = kd * (2.0f - adaptiveFactor);
        float deviation = input - m_targetAmount;
        m_p = deviation * adaptiveKp;
        m_i = (m_i + deviation) * ki;
        m_d = (deviation - m_lastDeviation) * adaptiveKd;
        m_i = wkClamp(m_i, -50.0f, 50.0f);
        float velocityComp = wkClamp(m_velocity * velocityGain, -20.0f, 20.0f);
        input = m_p + m_i + m_d + velocityComp;
        m_lastDeviation = deviation;
    }

    void maxPixel(float& input, int maxPixels) {
        if (std::fabs(input) > static_cast<float>(maxPixels)) {
            input = input > 0 ? static_cast<float>(maxPixels) : -static_cast<float>(maxPixels);
        }
    }

    int accumulateSubPixel(float input) {
        m_subPixel += input;
        int move = static_cast<int>(m_subPixel);
        m_subPixel -= static_cast<float>(move);
        return move;
    }

    void reset() {
        m_lastDeviation = 0;
        m_p = m_i = m_d = 0;
        m_subPixel = 0;
        m_lastInput = 0;
        m_velocity = 0;
    }

private:
    float m_targetAmount = 0;
    float m_lastDeviation = 0;
    float m_p = 0;
    float m_i = 0;
    float m_d = 0;
    float m_subPixel = 0;
    float m_lastInput = 0;
    float m_velocity = 0;
};

class WhizLockPidAxisController {
public:
    void reset() {
        m_integral = 0.0f;
        m_prevError = 0.0f;
        m_predVel = 0.0f;
        m_prevOut = 0.0f;
        m_inited = false;
    }

    float compute(float error, float dtSec, const WhizLockPidAxisConfig& axis, const WhizLockPidBaseConfig& base) {
        const float safeDt = std::clamp(dtSec, 0.001f, 0.12f);

        // 积分+预测死区：死区内 I + predict 输出为 0（更稳更不抖）
        const float dead = std::max(0.0f, base.kiDeadband);
        const bool inDead = std::fabs(error) <= dead;
        const float ki = std::max(0.0f, axis.ki);
        const float kiLim = static_cast<float>(std::max(0, base.kiLimit));

        // 使用位置式 PID：
        // P: p = kp*e
        // I: 使用 Whiz 内置 I 递推：m_i = (m_i + e) * ki
        //    这里把 m_integral 作为“当前 I 输出(m_i)”状态来保存，避免重复乘 ki。
        // D: d = kd*(e-e_prev)
        float p = axis.kp * error;
        if (ki <= 1e-6f) {
            // KI 关掉时不保留历史 I
            m_integral = 0.0f;
        } else if (!inDead) {
            // Whiz 内置 I：m_i = (m_i + e) * ki
            m_integral = (m_integral + error) * ki;
        } else {
            // 死区内让积分缓慢衰减，避免离开死区后被历史积分顶偏
            m_integral *= 0.92f;
        }
        // kiLimit：沿用现有 kiLimit 语义，限制的是 I 输出峰值
        if (kiLim > 0.0f) {
            m_integral = wkClamp(m_integral, -kiLim, kiLim);
        }

        // 死区内强制输出 I=0，但内部 I 状态保留衰减后的历史，用于离开死区后的自然恢复。
        float i = inDead ? 0.0f : m_integral;
        float d = axis.kd * (error - m_prevError);

        // 预测（前馈）：用误差变化率作为“速度”，再用 kiRate 做平滑（越低越慢越稳）
        const float kiRate = std::clamp(base.kiRate, 0.0f, 1.0f);
        const float vel = m_inited ? ((error - m_prevError) / safeDt) : 0.0f;
        m_predVel = m_predVel * (1.0f - kiRate) + vel * kiRate;
        float pred = inDead ? 0.0f : (axis.predict * m_predVel);
        if (inDead)
            i = 0.0f;

        // 分项限幅：0 表示不限制
        const float kpLim = static_cast<float>(std::max(0, base.kpLimit));
        const float kdLim = static_cast<float>(std::max(0, base.kdLimit));
        if (kpLim > 0.0f) p = wkClamp(p, -kpLim, kpLim);
        if (kiLim > 0.0f) {
            i = wkClamp(i, -kiLim, kiLim);
            pred = wkClamp(pred, -kiLim, kiLim);
        }
        if (kdLim > 0.0f) d = wkClamp(d, -kdLim, kdLim);

        const float lim = static_cast<float>(std::max(0, base.limit));
        float out = p + i + d + pred;
        // 先做一次 raw 输出限幅，建立“每帧最大步长”节奏
        if (lim > 0.0f)
            out = wkClamp(out, -lim, lim);

        // rate=平滑(0~1)：1=不平滑
        const float rate = std::clamp(axis.rate, 0.0f, 1.0f);
        if (!m_inited) {
            m_prevOut = out;
            m_inited = true;
        } else {
            out = m_prevOut * (1.0f - rate) + out * rate;
            m_prevOut = out;
        }
        // 平滑后再次限幅，防止参数切换或瞬态时越界。
        if (lim > 0.0f)
            out = wkClamp(out, -lim, lim);

        m_prevError = error;
        return out;
    }

private:
    float m_integral = 0.0f;
    float m_prevError = 0.0f;
    float m_predVel = 0.0f;
    float m_prevOut = 0.0f;
    bool m_inited = false;
};

class WhizAxiomPidAxisController {
public:
    void reset() {
        m_integral = 0.0f;
        m_prevError = 0.0f;
        m_hasPrev = false;
        m_stillTimeSec = 0.0f;
    }

    float compute(float error, float dtSec, float maxDistance, float kp, float ki, float kd,
        float integralClamp, bool dynamicKpEnabled, float dynamicKpStrength,
        bool yAxisZeroEnabled, float yAxisZeroDelaySec) {
        const float safeDt = std::clamp(dtSec, 0.001f, 0.12f);
        const float absErr = std::fabs(error);

        // 动态 P：误差越大，Kp 越大（强度可调）
        float kpEff = std::max(0.0f, kp);
        if (dynamicKpEnabled) {
            const float md = std::max(1.0f, maxDistance);
            const float t = wkClamp(absErr / md, 0.0f, 1.0f);
            const float s = std::clamp(dynamicKpStrength, 0.0f, 1.0f);
            kpEff *= (1.0f + s * t);
        }

        // I：积分抗饱和
        if (std::fabs(ki) <= 1e-6f) {
            m_integral = 0.0f;
        } else {
            m_integral += error * safeDt;
            const float cap = std::max(0.0f, integralClamp);
            if (cap > 0.0f) m_integral = wkClamp(m_integral, -cap, cap);
        }

        // D：按 dt 归一
        float deriv = 0.0f;
        if (m_hasPrev) deriv = (error - m_prevError) / safeDt;
        m_prevError = error;
        m_hasPrev = true;

        // Y 轴归零：长时间接近静止时清掉积分，抑制残留慢漂
        if (yAxisZeroEnabled) {
            const float stillErrThr = 0.5f;
            if (absErr <= stillErrThr) m_stillTimeSec += safeDt;
            else m_stillTimeSec = 0.0f;
            if (m_stillTimeSec >= std::max(0.0f, yAxisZeroDelaySec)) {
                m_integral = 0.0f;
            }
        }

        const float out = kpEff * error + std::max(0.0f, ki) * m_integral + std::max(0.0f, kd) * deriv;
        return out;
    }

private:
    float m_integral = 0.0f;
    float m_prevError = 0.0f;
    bool m_hasPrev = false;
    float m_stillTimeSec = 0.0f;
};
} // namespace

class WhizAimPipeline {
public:
    struct AsyncStats {
        bool running = false;
        unsigned long long producedA = 0;
        unsigned long long consumedB = 0;
        int stage2SleepMs = 0;
        int stage3SleepMs = 0;
    };

    ~WhizAimPipeline() {
        stopAsync();
    }

    AsyncStats getAsyncStats() const {
        AsyncStats s;
        s.running = m_asyncRunning.load(std::memory_order_relaxed);
        s.producedA = m_seqA.load(std::memory_order_relaxed);
        s.consumedB = m_seqB.load(std::memory_order_relaxed);
        s.stage2SleepMs = m_stage2SleepMs.load(std::memory_order_relaxed);
        s.stage3SleepMs = m_stage3SleepMs.load(std::memory_order_relaxed);
        return s;
    }

    WhizAimResult process(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
        float centerX, float centerY, const WhizConfig& cfg, float aimVerticalRatio, float deltaMs,
        bool blockYAxis, int aimXOffsetPx, bool crosshairFoundDisablesXOffset,
        float recoilAimOffsetX, float recoilAimOffsetY) {
        if (!cfg.pipeline.enabled) {
            stopAsync();
            return computeSync(boxes, indices, centerX, centerY, cfg, aimVerticalRatio, deltaMs, blockYAxis, aimXOffsetPx,
                crosshairFoundDisablesXOffset, recoilAimOffsetX, recoilAimOffsetY);
        }

        startAsync();
        m_stage2SleepMs.store(std::clamp(cfg.pipeline.stage2SleepMs, 0, 10), std::memory_order_relaxed);
        m_stage3SleepMs.store(std::clamp(cfg.pipeline.stage3SleepMs, 0, 10), std::memory_order_relaxed);

        AsyncInput in;
        in.boxes = boxes;
        in.indices = indices;
        in.centerX = centerX;
        in.centerY = centerY;
        in.cfg = cfg;
        in.aimVerticalRatio = aimVerticalRatio;
        in.deltaMs = deltaMs;
        in.blockYAxis = blockYAxis;
        in.aimXOffsetPx = aimXOffsetPx;
        in.crosshairFoundDisablesXOffset = crosshairFoundDisablesXOffset;
        in.recoilAimOffsetX = recoilAimOffsetX;
        in.recoilAimOffsetY = recoilAimOffsetY;
        {
            std::lock_guard<std::mutex> lk(m_aMutex);
            const unsigned long long seq = m_seqA.fetch_add(1ull, std::memory_order_relaxed) + 1ull;
            m_bufA[static_cast<size_t>(seq % 3ull)] = std::move(in);
        }
        m_aCv.notify_one();

        std::lock_guard<std::mutex> lk(m_cMutex);
        return m_latestOut;
    }

    void reset() {
        m_algX.reset();
        m_algY.reset();
        m_complexX.reset();
        m_complexY.reset();
        m_dynPidX.重置();
        m_dynPidY.重置();
        m_diffPred.reset();
        m_lockPidX.reset();
        m_lockPidY.reset();
        m_openPidX.reset();
        m_openPidY.reset();
        m_lastPidAlgorithm = -1;
        m_lockedValid = false;
        m_dynRangePctInit = false;
        m_kalman.reset();
        m_latestOut = {};
    }

private:
    struct AsyncInput {
        std::vector<WhizTargetBox> boxes;
        std::vector<int> indices;
        float centerX = 0.0f;
        float centerY = 0.0f;
        WhizConfig cfg{};
        float aimVerticalRatio = 0.5f;
        float deltaMs = 16.67f;
        bool blockYAxis = false;
        int aimXOffsetPx = 0;
        bool crosshairFoundDisablesXOffset = false;
        float recoilAimOffsetX = 0.0f;
        float recoilAimOffsetY = 0.0f;
    };

    void startAsync() {
        if (m_asyncRunning.load(std::memory_order_relaxed)) return;
        m_asyncRunning.store(true, std::memory_order_relaxed);
        m_stage2Thread = std::thread([this]() {
            unsigned long long last = 0;
            while (m_asyncRunning.load(std::memory_order_relaxed)) {
                AsyncInput in;
                {
                    std::unique_lock<std::mutex> lk(m_aMutex);
                    m_aCv.wait_for(lk, std::chrono::milliseconds(10), [&] {
                        return !m_asyncRunning.load(std::memory_order_relaxed) || m_seqA.load(std::memory_order_relaxed) > last;
                    });
                    if (!m_asyncRunning.load(std::memory_order_relaxed)) break;
                    const unsigned long long seq = m_seqA.load(std::memory_order_relaxed);
                    if (seq <= last) continue;
                    last = seq;
                    in = m_bufA[static_cast<size_t>(seq % 3ull)];
                }
                {
                    std::lock_guard<std::mutex> lk(m_bMutex);
                    const unsigned long long seq = m_seqB.fetch_add(1ull, std::memory_order_relaxed) + 1ull;
                    m_bufB[static_cast<size_t>(seq % 3ull)] = std::move(in);
                }
                m_bCv.notify_one();
                const int sleepMs = m_stage2SleepMs.load(std::memory_order_relaxed);
                if (sleepMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
            }
        });
        m_stage3Thread = std::thread([this]() {
            unsigned long long last = 0;
            while (m_asyncRunning.load(std::memory_order_relaxed)) {
                AsyncInput in;
                {
                    std::unique_lock<std::mutex> lk(m_bMutex);
                    m_bCv.wait_for(lk, std::chrono::milliseconds(10), [&] {
                        return !m_asyncRunning.load(std::memory_order_relaxed) || m_seqB.load(std::memory_order_relaxed) > last;
                    });
                    if (!m_asyncRunning.load(std::memory_order_relaxed)) break;
                    const unsigned long long seq = m_seqB.load(std::memory_order_relaxed);
                    if (seq <= last) continue;
                    last = seq;
                    in = m_bufB[static_cast<size_t>(seq % 3ull)];
                }
                WhizAimResult out = computeSync(in.boxes, in.indices, in.centerX, in.centerY, in.cfg, in.aimVerticalRatio,
                    in.deltaMs, in.blockYAxis, in.aimXOffsetPx, in.crosshairFoundDisablesXOffset,
                    in.recoilAimOffsetX, in.recoilAimOffsetY);
                {
                    std::lock_guard<std::mutex> lk(m_cMutex);
                    m_latestOut = out;
                }
                const int sleepMs = m_stage3SleepMs.load(std::memory_order_relaxed);
                if (sleepMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
            }
        });
    }

    void stopAsync() {
        if (!m_asyncRunning.exchange(false)) return;
        m_aCv.notify_all();
        m_bCv.notify_all();
        if (m_stage2Thread.joinable()) m_stage2Thread.join();
        if (m_stage3Thread.joinable()) m_stage3Thread.join();
    }

    WhizAimResult computeSync(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
        float centerX, float centerY, const WhizConfig& cfg, float aimVerticalRatio, float deltaMs,
        bool blockYAxis, int aimXOffsetPx, bool crosshairFoundDisablesXOffset,
        float recoilAimOffsetX, float recoilAimOffsetY) {
        if (indices.empty()) {
            m_lockedValid = false;
            m_kalman.reset();
            m_complexX.reset();
            m_complexY.reset();
            return {};
        }

        WhizTargetBox box = boxes[indices[0]];

        const WhizTargetBox* target = selectSticky(boxes, indices, centerX, centerY, cfg);
        if (!target) {
            m_complexX.reset();
            m_complexY.reset();
            return {};
        }
        box = *target;

        const float targetX = box.x + box.w * 0.5f;
        const float r = std::clamp(aimVerticalRatio, 0.0f, 1.0f);
        const float targetY = wkApplyLocationOffset(box, r);
        float x = targetX - centerX;
        float y = targetY - centerY;
        if (!(crosshairFoundDisablesXOffset && cfg.crosshairFinder.enabled))
            x += static_cast<float>(aimXOffsetPx);
        if (blockYAxis) y = 0.0f;
        // 与痞老板一致：检测态压枪偏移并入瞄准误差（让压枪通过 PID/算法链路输出，而不是额外下发位移）。
        x += recoilAimOffsetX;
        y += recoilAimOffsetY;

        WhizAimResult result;
        result.targetX = targetX;
        result.targetY = targetY;
        result.errorX = x;
        result.errorY = y;

        const auto nowRange = std::chrono::steady_clock::now();
        float pctX = static_cast<float>(std::clamp(cfg.aimRangePercent, 10, 100));
        float pctY = pctX;
        if (cfg.dynamicRangeEnabled) {
            const float maxX = static_cast<float>(std::clamp(cfg.dynamicRangeMaxXPercent, 10, 100));
            const float maxY = static_cast<float>(std::clamp(cfg.dynamicRangeMaxYPercent, 10, 100));
            const float minX = static_cast<float>(std::clamp(cfg.dynamicRangeMinXPercent, 1, static_cast<int>(maxX)));
            const float minY = static_cast<float>(std::clamp(cfg.dynamicRangeMinYPercent, 1, static_cast<int>(maxY)));
            float targetPctX = maxX;
            float targetPctY = maxY;
            if (m_dynRangeShrunk) {
                if (m_dynRangeHasLostAt) {
                    const int recoverMs = std::max(0, cfg.dynamicRangeRecoverDelayMs);
                    const auto lostMs = std::chrono::duration_cast<std::chrono::milliseconds>(nowRange - m_dynRangeLostAt).count();
                    if (lostMs >= recoverMs) {
                        m_dynRangeShrunk = false;
                        m_dynRangeHasLostAt = false;
                        targetPctX = maxX;
                        targetPctY = maxY;
                    } else {
                        targetPctX = minX;
                        targetPctY = minY;
                    }
                } else {
                    targetPctX = minX;
                    targetPctY = minY;
                }
            } else {
                targetPctX = maxX;
                targetPctY = maxY;
            }

            if (!m_dynRangePctInit) {
                m_dynRangePctX = maxX;
                m_dynRangePctY = maxY;
                m_dynRangePctInit = true;
            }

            const float dtMs = (deltaMs > 1e-3f) ? deltaMs : 16.67f;
            // 收缩速度放慢，扩张保持稍快，减少“瞬缩”感。
            const float shrinkAlpha = std::clamp(dtMs / 240.0f, 0.03f, 0.20f);
            const float expandAlpha = std::clamp(dtMs / 130.0f, 0.06f, 0.35f);
            const bool shrinking = (targetPctX < m_dynRangePctX) || (targetPctY < m_dynRangePctY);
            const float alpha = shrinking ? shrinkAlpha : expandAlpha;
            m_dynRangePctX += (targetPctX - m_dynRangePctX) * alpha;
            m_dynRangePctY += (targetPctY - m_dynRangePctY) * alpha;
            pctX = m_dynRangePctX;
            pctY = m_dynRangePctY;
        } else {
            m_dynRangePctInit = false;
        }

        float halfRangeX = centerX * pctX / 100.0f;
        float halfRangeY = centerY * pctY / 100.0f;
        const bool inRangeNow = !(std::fabs(x) > halfRangeX || std::fabs(y) > halfRangeY);

        // 将“实时有效范围”回传给 overlay，可视化与行为保持一致
        result.aimRangePctX = pctX;
        result.aimRangePctY = pctY;
        result.dynamicRangeActive = cfg.dynamicRangeEnabled;

        if (cfg.dynamicRangeEnabled) {
            if (inRangeNow) {
                m_dynRangeShrunk = true;
                m_dynRangeHasLostAt = false;
            } else if (m_dynRangeShrunk && !m_dynRangeHasLostAt) {
                m_dynRangeHasLostAt = true;
                m_dynRangeLostAt = nowRange;
            }
        } else {
            m_dynRangeShrunk = false;
            m_dynRangeHasLostAt = false;
        }

        if (!inRangeNow) {
            // 出瞄准有效范围后重置复杂模式状态：时间动态下次进入范围重新从 KPmin→KPmax 计时；积分/微分也不跨次残留。
            m_complexX.reset();
            m_complexY.reset();
            return result;
        }

        if (cfg.pidAlgorithm != m_lastPidAlgorithm) {
            m_algX.reset();
            m_algY.reset();
            m_complexX.reset();
            m_complexY.reset();
            m_dynPidX.重置();
            m_dynPidY.重置();
            m_diffPred.reset();
            m_lockPidX.reset();
            m_lockPidY.reset();
            m_axiomPidX.reset();
            m_axiomPidY.reset();
            m_openPidX.reset();
            m_openPidY.reset();
            m_kalman.reset();
            m_lastPidAlgorithm = cfg.pidAlgorithm;
        }

        const float dtMs = (deltaMs > 1e-3f) ? deltaMs : 16.67f;
        const float dtSec = std::clamp(dtMs / 1000.0f, 0.001f, 0.12f);
        float targetVelX = 0.0f;
        float targetVelY = 0.0f;
        if (cfg.kalman.enabled) {
            const float maxDt = std::max(1.0f, cfg.kalman.maxDtMs);
            const float useDtSec = std::clamp(dtMs, 1.0f, maxDt) / 1000.0f;
            m_kalman.update(x, y, useDtSec, cfg.kalman.processNoise, cfg.kalman.measureNoise, cfg.kalman.initialCovariance);
            const auto& ks = m_kalman.state();
            x = ks.x;
            y = ks.y;
            targetVelX = ks.vx;
            targetVelY = ks.vy;
        } else if (dtSec > 1e-5f) {
            targetVelX = (x - m_prevErrX) / dtSec;
            targetVelY = (y - m_prevErrY) / dtSec;
        }
        if (cfg.delayComp.enabled) {
            const float tComp = WhizComputeDelayCompSeconds(dtMs, 1u, cfg.delayComp.extraLatencyMs,
                cfg.delayComp.queueLatencyWeight, cfg.delayComp.deviceLatencyWeight, cfg.delayComp.maxCompensateMs);
            x += targetVelX * tComp;
            y += targetVelY * tComp;
        }

        m_prevErrX = x;
        m_prevErrY = y;

        if (cfg.pidEnabled) {
            if (cfg.pidAlgorithm == 1) {
                const float maxDistX = std::max(1.0f, halfRangeX);
                const float maxDistY = std::max(1.0f, halfRangeY);
                x = m_complexX.compute(x, dtMs, std::fabs(x), maxDistX, cfg.complexPid.axisX, static_cast<float>(cfg.maxPixels));
                y = m_complexY.compute(y, dtMs, std::fabs(y), maxDistY, cfg.complexPid.axisY, static_cast<float>(cfg.maxPixels));
            } else if (cfg.pidAlgorithm == 0) {
                if (cfg.adaptiveStrength > 0.0f || cfg.velocityGain > 0.0f) {
                    m_algX.adaptive(x, cfg.pX, cfg.iX, cfg.dX, cfg.adaptiveStrength, cfg.velocityGain);
                    m_algY.adaptive(y, cfg.pY, cfg.iY, cfg.dY, cfg.adaptiveStrength, cfg.velocityGain);
                } else {
                    m_algX.pid(x, cfg.pX, cfg.iX, cfg.dX);
                    m_algY.pid(y, cfg.pY, cfg.iY, cfg.dY);
                }
            } else if (cfg.pidAlgorithm == 2) {
                auto dcfg = cfg.dynamicThresholdPid;
                if (dcfg.autoParams) {
                    const float targetRatioX = std::clamp(box.w / std::max(1.0f, centerX * 2.0f), 0.0f, 1.0f);
                    const float targetRatioY = std::clamp(box.h / std::max(1.0f, centerY * 2.0f), 0.0f, 1.0f);
                    const float targetRatio = std::max(targetRatioX, targetRatioY);
                    const float autoHitThreshold = std::clamp(2.0f + 8.0f * targetRatio, 1.0f, 20.0f);
                    const float autoMinFactor = std::clamp(1.2f + 0.8f * (1.0f - targetRatio), 0.5f, 3.0f);
                    const float autoMaxFactor = std::clamp(autoMinFactor + 0.8f + 1.2f * targetRatio, autoMinFactor, 6.0f);
                    const float autoTransitionMidpoint = std::clamp(0.15f + 0.35f * targetRatio, 0.0f, 1.0f);
                    const float autoTransitionSharpness = std::clamp(3.0f + 7.0f * targetRatio, 1.0f, 20.0f);
                    const float autoMinStableFrames = std::clamp(2.0f + 2.0f * (1.0f - std::clamp(dtSec * 60.0f, 0.5f, 2.0f)), 1.0f, 6.0f);

                    if (dcfg.xyIndependent) {
                        dcfg.xHitThreshold = autoHitThreshold;
                        dcfg.yHitThreshold = autoHitThreshold;
                        dcfg.xMinFactor = autoMinFactor;
                        dcfg.yMinFactor = autoMinFactor;
                        dcfg.xMaxFactor = autoMaxFactor;
                        dcfg.yMaxFactor = autoMaxFactor;
                        dcfg.xTransitionMidpoint = autoTransitionMidpoint;
                        dcfg.yTransitionMidpoint = autoTransitionMidpoint;
                        dcfg.xTransitionSharpness = autoTransitionSharpness;
                        dcfg.yTransitionSharpness = autoTransitionSharpness;
                        dcfg.xMinStableFrames = autoMinStableFrames;
                        dcfg.yMinStableFrames = autoMinStableFrames;
                    } else {
                        dcfg.hitThreshold = autoHitThreshold;
                        dcfg.minFactor = autoMinFactor;
                        dcfg.maxFactor = autoMaxFactor;
                        dcfg.transitionMidpoint = autoTransitionMidpoint;
                        dcfg.transitionSharpness = autoTransitionSharpness;
                        dcfg.minStableFrames = autoMinStableFrames;
                    }
                }

                if (dcfg.xyIndependent) {
                    m_dynPidX.更新参数(dcfg.xKp, dcfg.xKi, dcfg.xKd);
                    m_dynPidY.更新参数(dcfg.yKp, dcfg.yKi, dcfg.yKd);
                    m_dynPidX.设置平滑因子(std::clamp(static_cast<double>(dcfg.smooth), 0.0, 1.0));
                    m_dynPidY.设置平滑因子(std::clamp(static_cast<double>(dcfg.smooth), 0.0, 1.0));
                    m_dynPidX.底层参数(dcfg.xHitThreshold, dcfg.xSpeedScale, dcfg.xMinFactor, dcfg.xMaxFactor,
                        dcfg.xTransitionSharpness, dcfg.xTransitionMidpoint, dcfg.xMinStableFrames, dcfg.xErrorTolerance);
                    m_dynPidY.底层参数(dcfg.yHitThreshold, dcfg.ySpeedScale, dcfg.yMinFactor, dcfg.yMaxFactor,
                        dcfg.yTransitionSharpness, dcfg.yTransitionMidpoint, dcfg.yMinStableFrames, dcfg.yErrorTolerance);
                } else {
                    m_dynPidX.更新参数(dcfg.kp, dcfg.ki, dcfg.kd);
                    m_dynPidY.更新参数(dcfg.kp, dcfg.ki, dcfg.kd);
                    m_dynPidX.设置平滑因子(std::clamp(static_cast<double>(dcfg.smooth), 0.0, 1.0));
                    m_dynPidY.设置平滑因子(std::clamp(static_cast<double>(dcfg.smooth), 0.0, 1.0));
                    m_dynPidX.底层参数(dcfg.hitThreshold, dcfg.speedScale, dcfg.minFactor, dcfg.maxFactor,
                        dcfg.transitionSharpness, dcfg.transitionMidpoint, dcfg.minStableFrames, dcfg.errorTolerance);
                    m_dynPidY.底层参数(dcfg.hitThreshold, dcfg.speedScale, dcfg.minFactor, dcfg.maxFactor,
                        dcfg.transitionSharpness, dcfg.transitionMidpoint, dcfg.minStableFrames, dcfg.errorTolerance);
                }

                const double imgW = std::max(1.0f, centerX * 2.0f);
                const double imgH = std::max(1.0f, centerY * 2.0f);
                x = static_cast<float>(m_dynPidX.控制循环(x, dtSec, std::max(1.0f, box.w), imgW));
                y = static_cast<float>(m_dynPidY.控制循环(y, dtSec, std::max(1.0f, box.h), imgH));
            } else if (cfg.pidAlgorithm == 3) {
                auto pcfg = cfg.diffPredictPid;
                if (pcfg.autoParams) {
                    const float motion = std::clamp((std::fabs(targetVelX) + std::fabs(targetVelY)) * 0.5f / 1200.0f, 0.0f, 1.0f);
                    pcfg.predWeightX = std::clamp(0.40f + 0.70f * motion, 0.10f, 1.80f);
                    pcfg.predWeightY = std::clamp(0.10f + 0.45f * motion, 0.05f, 1.20f);
                    pcfg.outputMax = std::clamp(static_cast<float>(cfg.maxPixels) * (1.0f + 0.8f * motion), 20.0f, 500.0f);
                    pcfg.alphaVel = std::clamp(0.15f + 0.35f * motion, 0.05f, 0.80f);
                    pcfg.alphaAcc = std::clamp(0.10f + 0.30f * motion, 0.05f, 0.80f);
                    pcfg.maxVel = std::clamp(1200.0f + 5000.0f * motion, 500.0f, 10000.0f);
                    pcfg.maxAcc = std::clamp(2200.0f + 9000.0f * motion, 800.0f, 20000.0f);
                }

                m_diffPred.kp = pcfg.kp;
                m_diffPred.ki = pcfg.ki;
                m_diffPred.kd = pcfg.kd;
                m_diffPred.predWeightX = pcfg.predWeightX;
                m_diffPred.predWeightY = pcfg.predWeightY;
                m_diffPred.initScale = pcfg.initScale;
                m_diffPred.rampTime = pcfg.rampTime;
                m_diffPred.outputMax = pcfg.outputMax;
                m_diffPred.iMax = pcfg.iMax;
                m_diffPred.dMax = pcfg.dMax;
                m_diffPred.predictor.alphaVel = pcfg.alphaVel;
                m_diffPred.predictor.alphaAcc = pcfg.alphaAcc;
                m_diffPred.predictor.maxVel = pcfg.maxVel;
                m_diffPred.predictor.maxAcc = pcfg.maxAcc;
                const auto out = m_diffPred.compute(x, y, dtSec);
                x = static_cast<float>(out[0]);
                y = static_cast<float>(out[1]);
            } else if (cfg.pidAlgorithm == 4) {
                auto lp = cfg.lockPid;
                if (lp.syncXY) {
                    lp.axisY = lp.axisX;
                    lp.baseY = lp.baseX;
                }
                x = m_lockPidX.compute(x, dtSec, lp.axisX, lp.baseX);
                y = m_lockPidY.compute(y, dtSec, lp.axisY, lp.baseY);
            } else if (cfg.pidAlgorithm == 5) {
                const auto& a = cfg.axiomPid;
                const float maxDistX = std::max(1.0f, halfRangeX);
                const float maxDistY = std::max(1.0f, halfRangeY);
                x = m_axiomPidX.compute(x, dtSec, maxDistX,
                    a.kpX, a.kiX, a.kdX,
                    a.integralClampX, a.dynamicKpEnabled, a.dynamicKpStrength,
                    /*yAxisZeroEnabled=*/false, /*yAxisZeroDelaySec=*/0.0f);
                y = m_axiomPidY.compute(y, dtSec, maxDistY,
                    a.kpY, a.kiY, a.kdY,
                    a.integralClampY, a.dynamicKpEnabled, a.dynamicKpStrength,
                    a.yAxisZeroEnabled, a.yAxisZeroDelaySec);
                const float cap = std::max(1.0f, static_cast<float>(cfg.maxPixels));
                x = wkClamp(x, -cap, cap);
                y = wkClamp(y, -cap, cap);
            } else if (cfg.pidAlgorithm == 6) {
                const auto& o = cfg.openSourcePid;
                m_openPidX.applyParams(o.kpX, o.kiX, o.kdX, o);
                m_openPidY.applyParams(o.kpY, o.kiY, o.kdY, o);
                x = m_openPidX.calculate(x);
                y = m_openPidY.calculate(y);
                const float cap = std::max(1.0f, static_cast<float>(cfg.maxPixels));
                x = wkClamp(x, -cap, cap);
                y = wkClamp(y, -cap, cap);
            }
        }

        bool isLockOn = false;
        if (cfg.lockOnEnabled && cfg.lockOnDistance > 0) {
            float dist = std::sqrt(x * x + y * y);
            if (dist < static_cast<float>(cfg.lockOnDistance) && dist > 0.1f) {
                float t = 1.0f - dist / static_cast<float>(cfg.lockOnDistance);
                float mul = 1.0f + (cfg.lockOnMultiplier - 1.0f) * t;
                x *= mul;
                y *= mul;
                isLockOn = true;
            }
        }

        if (cfg.pidAlgorithm == 0 && cfg.maxPixels > 0 && !isLockOn) {
            m_algX.maxPixel(x, cfg.maxPixels);
            m_algY.maxPixel(y, cfg.maxPixels);
        }

        if (cfg.debounceEnabled && cfg.debounceSize > 0) {
            if (std::fabs(x) < static_cast<float>(cfg.debounceSize) &&
                std::fabs(y) < static_cast<float>(cfg.debounceSize)) {
                return result;
            }
        }

        int moveX = cfg.subPixelEnabled ? m_algX.accumulateSubPixel(x) : static_cast<int>(std::lround(x));
        int moveY = cfg.subPixelEnabled ? m_algY.accumulateSubPixel(y) : static_cast<int>(std::lround(y));
        if (moveX == 0 && moveY == 0) return result;
        result.shouldMove = true;
        result.moveX = moveX;
        result.moveY = moveY;
        return result;
    }

    const WhizTargetBox* selectSticky(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
        float cx, float cy, const WhizConfig& cfg) {
        const int stickiness = std::clamp(cfg.targetStickiness, 0, 100);
        const int switchCooldownMs = std::clamp(cfg.plbTrack.targetSwitchCooldownMs, 0, 500);
        const float switchLeadFactor = 1.0f + static_cast<float>(std::clamp(cfg.plbTrack.targetSwitchLeadPercent, 0, 100)) / 100.0f;
        const bool singleTargetMode = cfg.plbTrack.preferNearestCrosshair;
        const float minIou = std::clamp(cfg.plbTrack.minIou, 0.0f, 1.0f);
        const float maxNormDist = std::max(0.05f, cfg.plbTrack.maxNormDist);
        const auto now = std::chrono::steady_clock::now();
        const float imgDiag = std::max(1.0f, std::sqrt((cx * 2.0f) * (cx * 2.0f) + (cy * 2.0f) * (cy * 2.0f)));

        const auto centerDistance = [&](const WhizTargetBox& b) {
            const float bx = b.x + b.w * 0.5f;
            const float by = b.y + b.h * 0.5f;
            const float dx = bx - cx;
            const float dy = by - cy;
            return std::sqrt(dx * dx + dy * dy);
        };
        const auto boxIou = [](const WhizTargetBox& a, const WhizTargetBox& b) {
            const float ax2 = a.x + a.w, ay2 = a.y + a.h;
            const float bx2 = b.x + b.w, by2 = b.y + b.h;
            const float ix1 = std::max(a.x, b.x), iy1 = std::max(a.y, b.y);
            const float ix2 = std::min(ax2, bx2), iy2 = std::min(ay2, by2);
            const float iw = std::max(0.0f, ix2 - ix1), ih = std::max(0.0f, iy2 - iy1);
            const float inter = iw * ih;
            const float ua = std::max(1.0f, a.w * a.h + b.w * b.h - inter);
            return inter / ua;
        };

        int nearest = indices[0];
        float nearestDistSq = std::numeric_limits<float>::max();
        for (int idx : indices) {
            const float bx = boxes[idx].x + boxes[idx].w * 0.5f;
            const float by = boxes[idx].y + boxes[idx].h * 0.5f;
            float dx = bx - cx;
            float dy = by - cy;
            float d = dx * dx + dy * dy;
            if (d < nearestDistSq) {
                nearestDistSq = d;
                nearest = idx;
            }
        }
        float nearestDist = std::sqrt(nearestDistSq);
        if (!m_lockedValid) {
            m_locked = boxes[nearest];
            m_lockedDist = nearestDist;
            m_lockedValid = true;
            m_lastTargetSwitchAt = now;
            return &m_locked;
        }

        int lockedIdx = -1;
        float lockedDist = std::numeric_limits<float>::max();
        float lockedScore = -1.0f;
        for (int idx : indices) {
            const float d = centerDistance(boxes[idx]);
            const float normD = d / imgDiag;
            const float iou = boxIou(m_locked, boxes[idx]);
            if (iou < minIou && normD > maxNormDist) continue;
            const float score = (1.0f - std::clamp(normD / std::max(maxNormDist, 1e-3f), 0.0f, 1.0f)) * 0.55f + iou * 0.45f;
            if (score > lockedScore) {
                lockedScore = score;
                lockedDist = d;
                lockedIdx = idx;
            }
        }

        const auto calcScore = [&](int idx) {
            const float d = centerDistance(boxes[idx]);
            const float normD = d / imgDiag;
            const float iou = boxIou(m_locked, boxes[idx]);
            return (1.0f - std::clamp(normD / std::max(maxNormDist, 1e-3f), 0.0f, 1.0f)) * 0.55f + iou * 0.45f;
        };
        const int challengerIdx = nearest;
        int chosenIdx = nearest;
        if (lockedIdx >= 0) {
            chosenIdx = lockedIdx;
            if (challengerIdx != lockedIdx) {
                const float challengerScore = calcScore(challengerIdx);
                const float stickyGuard = 1.0f + static_cast<float>(stickiness) / 250.0f;
                const float requiredLead = singleTargetMode
                    ? std::max(switchLeadFactor, stickyGuard)
                    : std::max(1.02f, switchLeadFactor * (1.0f - static_cast<float>(stickiness) / 400.0f));

                const bool passLead = (lockedScore <= 0.0f) || (challengerScore >= lockedScore * requiredLead);
                bool passCooldown = true;
                if (switchCooldownMs > 0) {
                    const auto sinceSwitchMs = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_lastTargetSwitchAt).count();
                    passCooldown = sinceSwitchMs >= switchCooldownMs;
                }
                if (passLead && passCooldown) chosenIdx = challengerIdx;
            }
        }

        m_locked = boxes[chosenIdx];
        m_lockedDist = centerDistance(m_locked);
        if (chosenIdx != lockedIdx) m_lastTargetSwitchAt = now;
        return &m_locked;
    }

private:
    struct DiffPredictor {
        double alphaVel = 0.25;
        double alphaAcc = 0.15;
        double maxVel = 3000.0;
        double maxAcc = 5000.0;
        std::array<double, 2> smoothedVel{0.0, 0.0};
        std::array<double, 2> smoothedAcc{0.0, 0.0};
        std::array<double, 2> prevSmoothedVel{0.0, 0.0};

        void reset() {
            smoothedVel = {0.0, 0.0};
            smoothedAcc = {0.0, 0.0};
            prevSmoothedVel = {0.0, 0.0};
        }

        std::array<double, 2> predict(const std::array<double, 2>& currErr,
            const std::array<double, 2>& prevErr,
            const std::array<double, 2>& prevOut,
            double dtSec) {
            if (dtSec <= 1e-6) return {0.0, 0.0};

            std::array<double, 2> velRaw{};
            for (int axis = 0; axis < 2; ++axis) {
                velRaw[axis] = ((currErr[axis] - prevErr[axis]) + prevOut[axis]) / dtSec;
                velRaw[axis] = std::clamp(velRaw[axis], -maxVel, maxVel);
                if (std::fabs(currErr[axis]) > 5.0 && ((velRaw[axis] > 0.0) != (currErr[axis] > 0.0))) velRaw[axis] *= 0.1;
            }

            prevSmoothedVel = smoothedVel;
            double adjAlphaVel = 1.0 - std::pow(1.0 - alphaVel, dtSec / 0.01);
            adjAlphaVel = std::clamp(adjAlphaVel, 0.05, 0.8);
            for (int axis = 0; axis < 2; ++axis) smoothedVel[axis] = adjAlphaVel * velRaw[axis] + (1.0 - adjAlphaVel) * smoothedVel[axis];

            std::array<double, 2> accRaw{};
            for (int axis = 0; axis < 2; ++axis) {
                accRaw[axis] = (smoothedVel[axis] - prevSmoothedVel[axis]) / dtSec;
                accRaw[axis] = std::clamp(accRaw[axis], -maxAcc, maxAcc);
                if (std::fabs(currErr[axis]) > 5.0 && ((accRaw[axis] > 0.0) != (currErr[axis] > 0.0))) accRaw[axis] *= 0.1;
            }

            double adjAlphaAcc = 1.0 - std::pow(1.0 - alphaAcc, dtSec / 0.01);
            adjAlphaAcc = std::clamp(adjAlphaAcc, 0.05, 0.8);
            for (int axis = 0; axis < 2; ++axis) smoothedAcc[axis] = adjAlphaAcc * accRaw[axis] + (1.0 - adjAlphaAcc) * smoothedAcc[axis];

            return {
                smoothedVel[0] * dtSec + 0.5 * smoothedAcc[0] * dtSec * dtSec,
                smoothedVel[1] * dtSec + 0.5 * smoothedAcc[1] * dtSec * dtSec
            };
        }
    };

    struct DiffPredictPidController {
        double kp = 0.45;
        double ki = 0.02;
        double kd = 0.04;
        double predWeightX = 0.5;
        double predWeightY = 0.1;
        double initScale = 0.6;
        double rampTime = 0.5;
        double outputMax = 150.0;
        double iMax = 100.0;
        double dMax = 50.0;

        std::array<double, 2> iTerm{0.0, 0.0};
        std::array<double, 2> lastError{0.0, 0.0};
        std::array<double, 2> lastRawError{0.0, 0.0};
        std::array<double, 2> lastOutput{0.0, 0.0};
        bool hasLastTime = false;
        double elapsedSec = 0.0;
        DiffPredictor predictor{};

        void reset() {
            iTerm = {0.0, 0.0};
            lastError = {0.0, 0.0};
            lastRawError = {0.0, 0.0};
            lastOutput = {0.0, 0.0};
            hasLastTime = false;
            elapsedSec = 0.0;
            predictor.reset();
        }

        std::array<double, 2> compute(double errX, double errY, double dtSec) {
            dtSec = std::clamp(dtSec, 0.001, 0.05);
            elapsedSec += dtSec;

            const std::array<double, 2> currRawError{errX, errY};
            std::array<double, 2> predDisplacement = predictor.predict(currRawError, lastRawError, lastOutput, dtSec);

            for (int axis = 0; axis < 2; ++axis) {
                const double maxPredAllowed = std::min(std::max(std::fabs(currRawError[axis]) * 1.5, 30.0), 60.0);
                predDisplacement[axis] = std::clamp(predDisplacement[axis], -maxPredAllowed, maxPredAllowed);
            }

            std::array<double, 2> fusionErr = {
                currRawError[0] + predDisplacement[0] * predWeightX,
                currRawError[1] + predDisplacement[1] * predWeightY
            };

            const double scale = (rampTime <= 1e-6 || elapsedSec >= rampTime)
                ? 1.0
                : initScale + (1.0 - initScale) * (elapsedSec / rampTime);
            const double realKp = kp * scale;

            std::array<double, 2> output{};
            for (int axis = 0; axis < 2; ++axis) {
                const double pTerm = fusionErr[axis] * realKp;
                iTerm[axis] += fusionErr[axis] * dtSec * ki;
                iTerm[axis] = std::clamp(iTerm[axis], -iMax, iMax);
                const double rawD = (fusionErr[axis] - lastError[axis]) / dtSec * kd;
                const double dCap = std::max(0.0, dMax);
                const double dTerm = std::clamp(rawD, -dCap, dCap);
                output[axis] = std::clamp(pTerm + iTerm[axis] + dTerm, -outputMax, outputMax);
            }

            lastError = fusionErr;
            lastRawError = currRawError;
            lastOutput = output;
            hasLastTime = true;
            return output;
        }
    };

    bool m_dynRangeShrunk = false;
    std::chrono::steady_clock::time_point m_dynRangeLostAt{};
    bool m_dynRangeHasLostAt = false;
    bool m_dynRangePctInit = false;
    float m_dynRangePctX = 0.0f;
    float m_dynRangePctY = 0.0f;
    WhizAlgorithm m_algX;
    WhizAlgorithm m_algY;
    WhizComplexPidAxisController m_complexX;
    WhizComplexPidAxisController m_complexY;
    PID m_dynPidX{0.30, 0.10, 0.10};
    PID m_dynPidY{0.30, 0.10, 0.10};
    DiffPredictPidController m_diffPred;
    WhizLockPidAxisController m_lockPidX;
    WhizLockPidAxisController m_lockPidY;
    WhizAxiomPidAxisController m_axiomPidX;
    WhizAxiomPidAxisController m_axiomPidY;
    WhizOpenSourcePidAxisController m_openPidX;
    WhizOpenSourcePidAxisController m_openPidY;
    int m_lastPidAlgorithm = -1;
    bool m_lockedValid = false;
    WhizTargetBox m_locked{};
    float m_lockedDist = std::numeric_limits<float>::max();
    std::chrono::steady_clock::time_point m_lastTargetSwitchAt{};
    WhizLowDimKalman2D m_kalman;
    float m_prevErrX = 0.0f;
    float m_prevErrY = 0.0f;

    std::atomic<bool> m_asyncRunning{false};
    std::thread m_stage2Thread;
    std::thread m_stage3Thread;
    std::array<AsyncInput, 3> m_bufA{};
    std::array<AsyncInput, 3> m_bufB{};
    std::mutex m_aMutex;
    std::mutex m_bMutex;
    std::mutex m_cMutex;
    std::condition_variable m_aCv;
    std::condition_variable m_bCv;
    std::atomic<unsigned long long> m_seqA{0};
    std::atomic<unsigned long long> m_seqB{0};
    WhizAimResult m_latestOut{};
    std::atomic<int> m_stage2SleepMs{0};
    std::atomic<int> m_stage3SleepMs{0};
};

