#pragma once

#include <memory>
#include <vector>

#include "WhizKid.Types.h"

/// 参考工程 ObjectTrackerModule（KalmanP）封装；与 WhizPlbTracker 二选一使用。
class WhizRefMotTracker {
public:
    WhizRefMotTracker();
    ~WhizRefMotTracker();
    WhizRefMotTracker(const WhizRefMotTracker&) = delete;
    WhizRefMotTracker& operator=(const WhizRefMotTracker&) = delete;

    void reset();

    bool pickTarget(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
        float cx, float cy, int aimRangePercent, int frameW, int frameH,
        float baseConf, int priorityClassId, int lagClassId, int otherClassId,
        const WhizPlbTrackConfig& cfg, WhizTargetBox& outBox, int& outOriginalIndex);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
