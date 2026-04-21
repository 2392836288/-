#include "WhizKid.Plankton.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <climits>
#include <chrono>
#include <opencv2/video/tracking.hpp>

namespace {

static float plbIou(const WhizTargetBox& a, const WhizTargetBox& b) {
    const float ax1 = a.x - a.w * 0.5f;
    const float ay1 = a.y - a.h * 0.5f;
    const float ax2 = a.x + a.w * 0.5f;
    const float ay2 = a.y + a.h * 0.5f;

    const float bx1 = b.x - b.w * 0.5f;
    const float by1 = b.y - b.h * 0.5f;
    const float bx2 = b.x + b.w * 0.5f;
    const float by2 = b.y + b.h * 0.5f;

    const float ix1 = std::max(ax1, bx1);
    const float iy1 = std::max(ay1, by1);
    const float ix2 = std::min(ax2, bx2);
    const float iy2 = std::min(ay2, by2);
    const float iw = std::max(0.0f, ix2 - ix1);
    const float ih = std::max(0.0f, iy2 - iy1);
    const float inter = iw * ih;
    const float areaA = std::max(0.0f, a.w) * std::max(0.0f, a.h);
    const float areaB = std::max(0.0f, b.w) * std::max(0.0f, b.h);
    const float u = areaA + areaB - inter;
    if (u <= 1e-6f) return 0.0f;
    return inter / u;
}

static float plbCenterDist(const WhizTargetBox& a, const WhizTargetBox& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return std::sqrt(dx * dx + dy * dy);
}

struct TrackState {
    int id = -1;
    int classId = -1;
    int missFrames = 0;
    int hitFrames = 0;
    int lastDetSlot = -1;
    float smoothedScore = 0.0f;
    WhizTargetBox box{};
    WhizTargetBox predicted{};
    cv::KalmanFilter kf;
    bool kfReady = false;
    std::chrono::steady_clock::time_point lastTs{};
};

static cv::KalmanFilter plbCreateKalman(const WhizTargetBox& box) {
    cv::KalmanFilter kf(8, 4, 0, CV_32F);
    cv::setIdentity(kf.transitionMatrix);
    kf.transitionMatrix.at<float>(0, 4) = 1.0f;
    kf.transitionMatrix.at<float>(1, 5) = 1.0f;
    kf.transitionMatrix.at<float>(2, 6) = 1.0f;
    kf.transitionMatrix.at<float>(3, 7) = 1.0f;

    kf.measurementMatrix = cv::Mat::zeros(4, 8, CV_32F);
    kf.measurementMatrix.at<float>(0, 0) = 1.0f;
    kf.measurementMatrix.at<float>(1, 1) = 1.0f;
    kf.measurementMatrix.at<float>(2, 2) = 1.0f;
    kf.measurementMatrix.at<float>(3, 3) = 1.0f;

    cv::setIdentity(kf.processNoiseCov, cv::Scalar::all(1e-2));
    cv::setIdentity(kf.measurementNoiseCov, cv::Scalar::all(6e-2));
    cv::setIdentity(kf.errorCovPost, cv::Scalar::all(2.0));
    kf.processNoiseCov.at<float>(4, 4) = 5e-2f;
    kf.processNoiseCov.at<float>(5, 5) = 5e-2f;
    kf.processNoiseCov.at<float>(6, 6) = 5e-2f;
    kf.processNoiseCov.at<float>(7, 7) = 5e-2f;

    const float cx = box.x;
    const float cy = box.y;
    const float w = std::max(1.0f, box.w);
    const float h = std::max(1.0f, box.h);
    kf.statePost = (cv::Mat_<float>(8, 1) << cx, cy, w, h, 0.0f, 0.0f, 0.0f, 0.0f);
    return kf;
}

static WhizTargetBox plbPredictBox(TrackState& t, float dtSec) {
    if (!t.kfReady) return t.box;
    t.kf.transitionMatrix.at<float>(0, 4) = dtSec;
    t.kf.transitionMatrix.at<float>(1, 5) = dtSec;
    t.kf.transitionMatrix.at<float>(2, 6) = dtSec;
    t.kf.transitionMatrix.at<float>(3, 7) = dtSec;
    cv::Mat pred = t.kf.predict();
    WhizTargetBox b = t.box;
    b.x = pred.at<float>(0);
    b.y = pred.at<float>(1);
    b.w = std::max(1.0f, pred.at<float>(2));
    b.h = std::max(1.0f, pred.at<float>(3));
    return b;
}

static void plbCorrectTrack(TrackState& t, const WhizTargetBox& det) {
    if (!t.kfReady) {
        t.kf = plbCreateKalman(det);
        t.kfReady = true;
        return;
    }
    cv::Mat meas = (cv::Mat_<float>(4, 1) << det.x, det.y, std::max(1.0f, det.w), std::max(1.0f, det.h));
    t.kf.correct(meas);
}

struct PlbTrackerImpl {
    std::vector<TrackState> tracks;
    int nextTrackId = 1;
    int lockedTrackId = -1;
    int switchCooldownLeft = 0;
};

static std::vector<int> plbHungarianSolve(const std::vector<std::vector<float>>& a) {
    const int n = static_cast<int>(a.size());
    if (n == 0) return {};
    const int m = static_cast<int>(a[0].size());
    const int N = std::max(n, m);
    std::vector<std::vector<float>> cost(N, std::vector<float>(N, 5.0f));
    for (int i = 0; i < n; ++i) for (int j = 0; j < m; ++j) cost[i][j] = a[i][j];

    std::vector<float> u(N + 1), v(N + 1);
    std::vector<int> p(N + 1), way(N + 1);
    for (int i = 1; i <= N; ++i) {
        p[0] = i;
        int j0 = 0;
        std::vector<float> minv(N + 1, std::numeric_limits<float>::max());
        std::vector<char> used(N + 1, false);
        do {
            used[j0] = true;
            int i0 = p[j0], j1 = 0;
            float delta = std::numeric_limits<float>::max();
            for (int j = 1; j <= N; ++j) if (!used[j]) {
                float cur = cost[i0 - 1][j - 1] - u[i0] - v[j];
                if (cur < minv[j]) { minv[j] = cur; way[j] = j0; }
                if (minv[j] < delta) { delta = minv[j]; j1 = j; }
            }
            for (int j = 0; j <= N; ++j) {
                if (used[j]) { u[p[j]] += delta; v[j] -= delta; }
                else minv[j] -= delta;
            }
            j0 = j1;
        } while (p[j0] != 0);
        do {
            int j1 = way[j0];
            p[j0] = p[j1];
            j0 = j1;
        } while (j0);
    }

    std::vector<int> ans(n, -1);
    for (int j = 1; j <= N; ++j) {
        if (p[j] >= 1 && p[j] <= n && j <= m) ans[p[j] - 1] = j - 1;
    }
    return ans;
}

} // namespace

struct WhizPlbTracker::Impl {
    PlbTrackerImpl st;
};

WhizPlbTracker::WhizPlbTracker() : impl_(std::make_unique<Impl>()) {}
WhizPlbTracker::~WhizPlbTracker() = default;

void WhizPlbTracker::reset() {
    impl_->st = PlbTrackerImpl{};
}

bool WhizPlbTracker::pickTarget(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
    float cx, float cy, int aimRangePercent, int frameW, int frameH,
    float baseConf, int priorityClassId, int lagClassId, int otherClassId,
    const WhizPlbTrackConfig& cfg, WhizTargetBox& outBox, int& outOriginalIndex) {
    if (indices.empty()) {
        reset();
        return false;
    }

    auto& st = impl_->st;
    const float halfRangeX = cx * static_cast<float>(std::clamp(aimRangePercent, 10, 100)) / 100.0f;
    const float halfRangeY = cy * static_cast<float>(std::clamp(aimRangePercent, 10, 100)) / 100.0f;
    const float diag = std::sqrt(static_cast<float>(frameW * frameW + frameH * frameH));
    const float maxDist = std::max(0.0f, cfg.maxNormDist) * std::max(1.0f, diag);
    const float minIou = std::max(0.0f, cfg.minIou);
    const float scoreBlend = std::clamp(cfg.scoreBlend, 0.0f, 0.99f);
    const float minTrackScore = std::max(0.0f, baseConf * std::clamp(cfg.minScoreFactor, 0.0f, 1.0f));
    const float costMax = 5.0f;

    auto inFov = [&](const WhizTargetBox& b) {
        return std::fabs(b.x - cx) <= halfRangeX && std::fabs(b.y - cy) <= halfRangeY;
    };

    std::vector<WhizTargetBox> dets;
    dets.reserve(indices.size());
    for (int s = 0; s < static_cast<int>(indices.size()); ++s) {
        WhizTargetBox d = boxes[indices[static_cast<size_t>(s)]];
        dets.push_back(d);
    }

    if (st.switchCooldownLeft > 0) --st.switchCooldownLeft;

    const auto nowTs = std::chrono::steady_clock::now();
    for (auto& t : st.tracks) {
        float dtSec = 1.0f / 60.0f;
        if (t.lastTs.time_since_epoch().count() > 0) {
            dtSec = std::chrono::duration<float>(nowTs - t.lastTs).count();
            dtSec = std::clamp(dtSec, 1.0f / 240.0f, 0.2f);
        }
        t.predicted = plbPredictBox(t, dtSec);
        t.lastDetSlot = -1;
    }

    const int tn = static_cast<int>(st.tracks.size());
    const int dn = static_cast<int>(dets.size());
    std::vector<std::vector<float>> cost(std::max(0, tn), std::vector<float>(std::max(0, dn), costMax));
    for (int ti = 0; ti < tn; ++ti) {
        for (int di = 0; di < dn; ++di) {
            const auto& tr = st.tracks[ti];
            const auto& dt = dets[di];
            const float iou = plbIou(tr.predicted, dt);
            const float dist = plbCenterDist(tr.predicted, dt);
            const float distNorm = dist / std::max(1.0f, diag);
            if (iou < minIou && dist > maxDist) continue;
            cost[ti][di] = (1.0f - iou) + distNorm;
        }
    }

    std::vector<int> assign = tn > 0 ? plbHungarianSolve(cost) : std::vector<int>{};
    std::vector<char> detUsed(dn, false);

    for (int ti = 0; ti < tn; ++ti) {
        int di = (ti < static_cast<int>(assign.size())) ? assign[ti] : -1;
        bool matched = di >= 0 && di < dn && cost[ti][di] < costMax;
        auto& t = st.tracks[ti];
        if (matched) {
            t.box = dets[di];
            plbCorrectTrack(t, dets[di]);
            t.predicted = t.box;
            t.missFrames = 0;
            t.hitFrames++;
            t.lastDetSlot = di;
            t.lastTs = nowTs;
            if (t.smoothedScore <= 0.0f) t.smoothedScore = t.box.score;
            else t.smoothedScore = t.smoothedScore * scoreBlend + t.box.score * (1.0f - scoreBlend);
            detUsed[di] = true;
        } else {
            t.missFrames++;
        }
    }

    for (int di = 0; di < dn; ++di) {
        if (detUsed[di]) continue;
        if (!inFov(dets[di])) continue;
        if (dets[di].score < minTrackScore) continue;
        TrackState t;
        t.id = st.nextTrackId++;
        t.classId = dets[di].classId;
        t.box = dets[di];
        t.predicted = dets[di];
        t.smoothedScore = dets[di].score;
        t.hitFrames = 1;
        t.lastDetSlot = di;
        t.kf = plbCreateKalman(dets[di]);
        t.kfReady = true;
        t.lastTs = nowTs;
        st.tracks.push_back(t);
    }

    st.tracks.erase(std::remove_if(st.tracks.begin(), st.tracks.end(), [&](const TrackState& t) {
        return t.missFrames > std::max(0, cfg.maxMissFrames);
    }), st.tracks.end());

    if (st.lockedTrackId >= 0) {
        bool foundLocked = false;
        for (const auto& t : st.tracks) {
            if (t.id == st.lockedTrackId) { foundLocked = true; break; }
        }
        if (!foundLocked) st.lockedTrackId = -1;
    }

    auto findTrackById = [&](int id) -> TrackState* {
        for (auto& t : st.tracks) if (t.id == id) return &t;
        return nullptr;
    };

    auto trackPriority = [&](const TrackState& t) -> int {
        if (priorityClassId >= 0 && t.classId == priorityClassId) return 0;
        if (lagClassId >= 0 && t.classId == lagClassId) return 1;
        if (otherClassId >= 0 && t.classId == otherClassId) return 2;
        return 99;
    };

    // tie-break 决策顺序（显式约定，便于长期维护与对齐）：
    // 1) 优先保持已锁定轨迹（满足 miss/hit/score/FOV 约束）
    // 2) 若需重选，先比类别优先级（priority 小者优先）
    // 3) 同优先级时，比距离（离准心更近优先）
    // 4) 距离几乎相同时，比稳定度（hitFrames 更高优先）
    // 5) 仍相同时，比平滑分数（smoothedScore 更高优先）
    // 6) 若候选与当前锁定不同且仍在冷却期，拒绝切换
    TrackState* chosen = nullptr;
    TrackState* locked = findTrackById(st.lockedTrackId);
    if (locked && locked->missFrames <= std::max(0, cfg.keepLockedMiss)
        && locked->smoothedScore >= minTrackScore && inFov(locked->predicted) && trackPriority(*locked) != 99) {
        chosen = locked;
    }
    if (!locked && st.lockedTrackId != -1) {
        st.lockedTrackId = -1;
        st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
    }

    if (!chosen) {
        int bestPri = std::numeric_limits<int>::max();
        unsigned int bestDistSq = UINT_MAX;
        float bestScore = -1.0f;
        int bestHit = -1;
        TrackState* bestAny = nullptr;
        for (auto& t : st.tracks) {
            if (t.smoothedScore < minTrackScore) continue;
            if (!inFov(t.predicted)) continue;
            const int pri = trackPriority(t);
            if (pri == 99) continue;
            const float dx = t.predicted.x - cx;
            const float dy = t.predicted.y - cy;
            const unsigned int distSq = static_cast<unsigned int>(dx * dx + dy * dy);
            const float s = t.smoothedScore;
            if (!bestAny || pri < bestPri ||
                (pri == bestPri && (distSq < bestDistSq ||
                (distSq == bestDistSq && (t.hitFrames > bestHit || (t.hitFrames == bestHit && s > bestScore)))))) {
                bestPri = pri;
                bestDistSq = distSq;
                bestScore = s;
                bestHit = t.hitFrames;
                bestAny = &t;
            }
        }
        if (!bestAny) {
            if (st.lockedTrackId != -1) {
                st.lockedTrackId = -1;
                st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
            }
            return false;
        }

        if (st.lockedTrackId >= 0 && st.lockedTrackId != bestAny->id && st.switchCooldownLeft > 0) {
            return false;
        }

        chosen = bestAny;
        if (st.lockedTrackId != chosen->id) {
            st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
            st.lockedTrackId = chosen->id;
        }
    }

    outBox = chosen->missFrames == 0 ? chosen->box : chosen->predicted;
    outOriginalIndex = chosen->lastDetSlot;
    return true;
}

void whizPlbRecoilResetRuntime(WhizPlbRecoilRuntime& rt) {
    rt = WhizPlbRecoilRuntime{};
}

static size_t plbTripletCount(const std::vector<int>& x, const std::vector<int>& y, const std::vector<int>& ms) {
    return std::min({ x.size(), y.size(), ms.size() });
}

std::pair<int, int> whizPlbRecoilComputeShift(WhizPlbRecoilRuntime& rt, const WhizPlbRecoilConfig& cfg,
    bool aimKeyDown, bool physicalLeft, bool triggerRecoilActive, bool /*hasAimTargetForAim*/) {
    if (!cfg.enabled) return {0, 0};

    if (!aimKeyDown) {
        if (rt.lastAimKeyDown) whizPlbRecoilResetRuntime(rt);
        rt.lastAimKeyDown = false;
        rt.lastPhysicalLeftKeyPressed = physicalLeft;
        rt.lastTriggerRecoilActive = triggerRecoilActive;
        return {0, 0};
    }
    rt.lastAimKeyDown = true;

    const bool leftKeyReleased = !physicalLeft && rt.lastPhysicalLeftKeyPressed;
    const bool triggerStopped = !triggerRecoilActive && rt.lastTriggerRecoilActive && !physicalLeft;
    if (leftKeyReleased || triggerStopped) {
        whizPlbRecoilResetRuntime(rt);
        rt.lastPhysicalLeftKeyPressed = physicalLeft;
        rt.lastTriggerRecoilActive = triggerRecoilActive;
        rt.lastAimKeyDown = true;
        return {0, 0};
    }
    rt.lastPhysicalLeftKeyPressed = physicalLeft;
    rt.lastTriggerRecoilActive = triggerRecoilActive;

    const bool logicalLeft = physicalLeft || triggerRecoilActive;
    if (!logicalLeft) return {0, 0};

    const size_t n = plbTripletCount(cfg.recoilX, cfg.recoilY, cfg.recoilMs);
    if (n == 0) return {0, 0};

    auto now = std::chrono::steady_clock::now();

    int i = rt.recoilIndex;
    if (i < 0 || static_cast<size_t>(i) >= n) {
        rt.recoilIndex = 0;
        rt.recoilLastTime = now;
    }
    i = rt.recoilIndex;
    const int dt = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now - rt.recoilLastTime).count());
    if (dt >= cfg.recoilMs[static_cast<size_t>(i)]) {
        const int mx = cfg.recoilX[static_cast<size_t>(i)];
        const int my = cfg.recoilY[static_cast<size_t>(i)];
        rt.recoilLastTime = now;
        rt.recoilIndex = i + 1;
        if (static_cast<size_t>(rt.recoilIndex) >= n) rt.recoilIndex = 0;
        return {mx, my};
    }
    return {0, 0};
}

std::pair<float, float> whizPlbRecoilAimOffsetForTriggerPx(const WhizPlbRecoilRuntime& rt, const WhizPlbRecoilConfig& cfg) {
    if (!cfg.enabled) return {0.0f, 0.0f};
    const size_t n = plbTripletCount(cfg.recoilX, cfg.recoilY, cfg.recoilMs);
    if (n == 0) return {0.0f, 0.0f};
    size_t idx = 0;
    if (rt.recoilIndex > 0)
        idx = static_cast<size_t>(rt.recoilIndex - 1);
    if (idx >= n) idx = n - 1;
    return {static_cast<float>(cfg.recoilX[idx]), static_cast<float>(cfg.recoilY[idx])};
}

void whizSimpleRecoilResetRuntime(WhizSimpleRecoilRuntime& rt) {
    rt = WhizSimpleRecoilRuntime{};
}

std::pair<int, int> whizSimpleRecoilComputeShift(WhizSimpleRecoilRuntime& rt, const WhizConfig& cfg,
    bool aimKeyDown, bool physicalLeft, bool triggerRecoilActive, bool allowRecoilTarget) {
    if (!cfg.plbRecoil.enabled) return {0, 0};

    if (!aimKeyDown) {
        if (rt.lastAimKeyDown) whizSimpleRecoilResetRuntime(rt);
        rt.lastAimKeyDown = false;
        rt.lastPhysicalLeftKeyPressed = physicalLeft;
        rt.lastTriggerRecoilActive = triggerRecoilActive;
        return {0, 0};
    }
    rt.lastAimKeyDown = true;

    const bool leftKeyReleased = !physicalLeft && rt.lastPhysicalLeftKeyPressed;
    const bool triggerStopped = !triggerRecoilActive && rt.lastTriggerRecoilActive && !physicalLeft;
    if (leftKeyReleased || triggerStopped) {
        whizSimpleRecoilResetRuntime(rt);
        rt.lastPhysicalLeftKeyPressed = physicalLeft;
        rt.lastTriggerRecoilActive = triggerRecoilActive;
        rt.lastAimKeyDown = true;
        return {0, 0};
    }
    rt.lastPhysicalLeftKeyPressed = physicalLeft;
    rt.lastTriggerRecoilActive = triggerRecoilActive;

    const bool logicalLeft = physicalLeft || triggerRecoilActive;
    if (!logicalLeft) return {0, 0};

    if (cfg.simpleRecoilOnlyWhenLocked && !allowRecoilTarget) return {0, 0};

    const int total = std::max(0, cfg.simpleRecoilTotalPx);
    const int step = std::max(1, cfg.simpleRecoilStepPx);
    const int delayMs = std::max(0, cfg.simpleRecoilStartDelayMs);
    // 简易压枪按固定时间节拍出力，避免“按帧计算”在高帧率下力度过大。
    constexpr int kSimpleRecoilStepIntervalMs = 16;

    // total=0 仍表示关闭简单压枪；达到总长度后按“轮次”循环（每轮都会重新走延迟）。
    if (total == 0) return {0, 0};

    const auto now = std::chrono::steady_clock::now();
    if (!rt.burstActive) {
        rt.burstStart = now;
        rt.lastStepTime = now;
        rt.burstActive = true;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - rt.burstStart).count();
    if (elapsed < delayMs) return {0, 0};
    const auto stepElapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - rt.lastStepTime).count();
    if (stepElapsed < kSimpleRecoilStepIntervalMs) return {0, 0};

    const int remain = total - rt.totalMovedY;
    const int dy = std::min(step, std::max(0, remain));
    rt.totalMovedY += dy;
    rt.lastStepTime = now;
    if (rt.totalMovedY >= total) {
        // 一轮结束：下一帧开始新一轮（重新计时 delay）。
        rt.totalMovedY = 0;
        rt.burstActive = false;
    }
    return {0, dy};
}
