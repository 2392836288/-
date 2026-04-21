#pragma once

#include "WhizKid.Types.h"

#include <memory>
#include <vector>

/// 目标跟踪（锁定 + IoU/中心距离关联），关闭时不影响原有选靶逻辑。
class WhizPlbTracker {
public:
    WhizPlbTracker();
    ~WhizPlbTracker();
    WhizPlbTracker(const WhizPlbTracker&) = delete;
    WhizPlbTracker& operator=(const WhizPlbTracker&) = delete;

    void reset();
    /// 在 indices 中选一个：outOriginalIndex 为 indices 向量中的下标；失败返回 false。
    bool pickTarget(const std::vector<WhizTargetBox>& boxes, const std::vector<int>& indices,
        float cx, float cy, int aimRangePercent, int frameW, int frameH,
        float baseConf, int priorityClassId, int lagClassId, int otherClassId,
        const WhizPlbTrackConfig& cfg, WhizTargetBox& outBox, int& outOriginalIndex);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

void whizPlbRecoilResetRuntime(WhizPlbRecoilRuntime& rt);

/// 计算本帧压枪像素偏移；单套 recoilX/Y/Ms 曲线，与是否锁定目标无关。
std::pair<int, int> whizPlbRecoilComputeShift(WhizPlbRecoilRuntime& rt, const WhizPlbRecoilConfig& cfg,
    bool aimKeyDown, bool physicalLeft, bool triggerRecoilActive, bool hasAimTargetForAim);

/// 计算 LastDistance 时叠加到 aimXf/aimYf 的表内偏移（按当前 recoil 索引，非单帧鼠标步进）
std::pair<float, float> whizPlbRecoilAimOffsetForTriggerPx(const WhizPlbRecoilRuntime& rt, const WhizPlbRecoilConfig& cfg);

void whizSimpleRecoilResetRuntime(WhizSimpleRecoilRuntime& rt);

/// 简易压枪：垂直向下累计 simpleRecoilTotalPx，步进 simpleRecoilStepPx。
std::pair<int, int> whizSimpleRecoilComputeShift(WhizSimpleRecoilRuntime& rt, const WhizConfig& cfg,
    bool aimKeyDown, bool physicalLeft, bool triggerRecoilActive, bool allowRecoilTarget);
