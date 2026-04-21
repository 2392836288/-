#include "WhizKid.RefMotTracker.h"

#include "ObjectTrackerRef/KalmanFilter.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

static float refIouCenter(const WhizTargetBox& a, const WhizTargetBox& b) {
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

static int bestDetSlotForBox(const WhizTargetBox& pred, const std::vector<WhizTargetBox>& dets) {
    int best = -1;
    float bestIou = 0.0f;
    for (int di = 0; di < static_cast<int>(dets.size()); ++di) {
        const float iou = refIouCenter(pred, dets[di]);
        if (iou > bestIou) {
            bestIou = iou;
            best = di;
        }
    }
    if (best >= 0 && bestIou >= 1e-3f) return best;
    float bestDistSq = std::numeric_limits<float>::max();
    for (int di = 0; di < static_cast<int>(dets.size()); ++di) {
        const float dx = pred.x - dets[di].x;
        const float dy = pred.y - dets[di].y;
        const float d2 = dx * dx + dy * dy;
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            best = di;
        }
    }
    return best;
}

} // namespace

struct WhizRefMotTracker::Impl {
    KalmanP kalman{};
    int lockedTrackId = -1;
    int switchCooldownLeft = 0;
    int lastRefGen = -1;
    int lastRefTerm = -1;
    float lastVx = 0.0f;
    float lastVy = 0.0f;
    float lastWn = 0.0f;
    float lastHn = 0.0f;
    float lastR = 0.0f;
};

WhizRefMotTracker::WhizRefMotTracker() : impl_(std::make_unique<Impl>()) {}
WhizRefMotTracker::~WhizRefMotTracker() = default;

void WhizRefMotTracker::reset() {
    impl_->kalman.reset(true);
    impl_->lockedTrackId = -1;
    impl_->switchCooldownLeft = 0;
    impl_->lastRefGen = -1;
}

bool WhizRefMotTracker::pickTarget(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
    float cx, float cy, int aimRangePercent, int frameW, int frameH,
    float baseConf, int priorityClassId, int lagClassId, int otherClassId,
    const WhizPlbTrackConfig& cfg, WhizTargetBox& outBox, int& outOriginalIndex) {
    auto& st = *impl_;
    if (indices.empty()) {
        reset();
        return false;
    }

    const int rg = std::max(1, cfg.refGenerate);
    const int rt = std::max(1, cfg.refTerminate);
    if (st.lastRefGen != rg || st.lastRefTerm != rt || st.lastVx != cfg.refVxNoise || st.lastVy != cfg.refVyNoise
        || st.lastWn != cfg.refWNoise || st.lastHn != cfg.refHNoise || st.lastR != cfg.refRStd) {
        st.kalman.reset(true);
        st.kalman.init(rg, rt, cfg.refVxNoise, cfg.refVyNoise, cfg.refWNoise, cfg.refHNoise, cfg.refRStd);
        st.lastRefGen = rg;
        st.lastRefTerm = rt;
        st.lastVx = cfg.refVxNoise;
        st.lastVy = cfg.refVyNoise;
        st.lastWn = cfg.refWNoise;
        st.lastHn = cfg.refHNoise;
        st.lastR = cfg.refRStd;
    }

    const float halfRangeX = cx * static_cast<float>(std::clamp(aimRangePercent, 10, 100)) / 100.0f;
    const float halfRangeY = cy * static_cast<float>(std::clamp(aimRangePercent, 10, 100)) / 100.0f;
    const float minTrackScore = std::max(0.0f, baseConf * std::clamp(cfg.minScoreFactor, 0.0f, 1.0f));

    auto inFov = [&](const WhizTargetBox& b) {
        return std::fabs(b.x - cx) <= halfRangeX && std::fabs(b.y - cy) <= halfRangeY;
    };

    std::vector<WhizTargetBox> dets;
    dets.reserve(indices.size());
    for (int s = 0; s < static_cast<int>(indices.size()); ++s) {
        dets.push_back(boxes[indices[static_cast<size_t>(s)]]);
    }

    if (st.switchCooldownLeft > 0) --st.switchCooldownLeft;

    std::vector<DetectionObject> input;
    input.reserve(dets.size());
    for (const auto& d : dets) {
        DetectionObject o{};
        o.bbox.x = d.x - d.w * 0.5f;
        o.bbox.y = d.y - d.h * 0.5f;
        o.bbox.width = std::max(1.0f, d.w);
        o.bbox.height = std::max(1.0f, d.h);
        o.label = d.classId;
        o.prob = d.score;
        input.push_back(o);
    }

    std::vector<DetectionObject> output;
    st.kalman.predict(input, output);

    struct Cand {
        WhizTargetBox box{};
        int trackId = 0;
        int bestDetSlot = -1;
    };
    std::vector<Cand> cands;
    cands.reserve(output.size());
    for (const auto& o : output) {
        WhizTargetBox b{};
        b.x = o.bbox.x + o.bbox.width * 0.5f;
        b.y = o.bbox.y + o.bbox.height * 0.5f;
        b.w = std::max(1.0f, o.bbox.width);
        b.h = std::max(1.0f, o.bbox.height);
        b.classId = o.label;
        b.score = o.prob;
        Cand c;
        c.box = b;
        c.trackId = o.track_id;
        c.bestDetSlot = bestDetSlotForBox(b, dets);
        cands.push_back(c);
    }

    auto trackPriority = [&](const WhizTargetBox& t) -> int {
        if (priorityClassId >= 0 && t.classId == priorityClassId) return 0;
        if (lagClassId >= 0 && t.classId == lagClassId) return 1;
        if (otherClassId >= 0 && t.classId == otherClassId) return 2;
        return 99;
    };

    if (st.lockedTrackId >= 0) {
        bool found = false;
        for (const auto& c : cands) {
            if (c.trackId == st.lockedTrackId) { found = true; break; }
        }
        if (!found) {
            st.lockedTrackId = -1;
            st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
        }
    }

    Cand* chosen = nullptr;
    Cand* locked = nullptr;
    for (auto& c : cands) {
        if (c.trackId == st.lockedTrackId) locked = &c;
    }
    if (locked && locked->box.score >= minTrackScore && inFov(locked->box) && trackPriority(locked->box) != 99) {
        chosen = locked;
    }

    if (!chosen) {
        int bestPri = std::numeric_limits<int>::max();
        unsigned int bestDistSq = std::numeric_limits<unsigned int>::max();
        float bestScore = -1.0f;
        Cand* bestAny = nullptr;
        for (auto& c : cands) {
            if (c.box.score < minTrackScore) continue;
            if (!inFov(c.box)) continue;
            const int pri = trackPriority(c.box);
            if (pri == 99) continue;
            const float dx = c.box.x - cx;
            const float dy = c.box.y - cy;
            const unsigned int distSq = static_cast<unsigned int>(dx * dx + dy * dy);
            const float s = c.box.score;
            if (!bestAny || pri < bestPri ||
                (pri == bestPri && (distSq < bestDistSq || (distSq == bestDistSq && s > bestScore)))) {
                bestPri = pri;
                bestDistSq = distSq;
                bestScore = s;
                bestAny = &c;
            }
        }
        if (!bestAny) {
            if (st.lockedTrackId != -1) {
                st.lockedTrackId = -1;
                st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
            }
            return false;
        }
        if (st.lockedTrackId >= 0 && st.lockedTrackId != bestAny->trackId && st.switchCooldownLeft > 0) {
            return false;
        }
        chosen = bestAny;
        if (st.lockedTrackId != chosen->trackId) {
            st.switchCooldownLeft = std::max(0, (cfg.targetSwitchCooldownMs + 15) / 16);
            st.lockedTrackId = chosen->trackId;
        }
    }

    outBox = chosen->box;
    outOriginalIndex = chosen->bestDetSlot;
    (void)frameW;
    (void)frameH;
    return true;
}
