#include "WhizKid.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <filesystem>
#include <unordered_set>
#include <fstream>
#include <cstdlib>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
extern ImGuiContext* g_whizImguiContext;

bool WhizKidPlugin::isAnyAimDown(const WhizConfig& c) const {
    if (c.manualModeEnabled) {
        if (!m_enabled.load() || !m_isConnected) return false;
        // 手搓模式：不依赖热键，按勾选持续运行（宏/背闪/死区等也会走各自逻辑）
        return c.manualContinuousAim ||
               c.manualContinuousTrigger ||
               c.manualRecoil ||
               c.macro.flashEnabled ||
               c.macro.stopEnabled ||
               c.macro.adsEnabled ||
               c.macro.flashDodgeEnabled ||
               c.deadzone.enabled ||
               c.humanize.enabled ||
               c.plbRecoil.enabled;
    }
    const auto isPressed = [&](int keyId) -> bool {
        if (keyId <= 0) return false;
        if (c.deviceType == WhizDeviceType::SendInput) {
            int vk = 0;
            switch (keyId) {
            case 1: vk = VK_LBUTTON; break;
            case 2: vk = VK_RBUTTON; break;
            case 3: vk = VK_MBUTTON; break;
            case 4: vk = VK_XBUTTON1; break;
            case 5: vk = VK_XBUTTON2; break;
            case 6: vk = VK_SHIFT; break;
            default: vk = 0; break;
            }
            return vk > 0 && ((GetAsyncKeyState(vk) & 0x8000) != 0);
        }
        switch (keyId) {
        case 1: return monitorMouseLeft() != 0;
        case 2: return monitorMouseRight() != 0;
        case 3: return monitorMouseMiddle() != 0;
        case 4: return monitorMouseSide1() != 0;
        case 5: return monitorMouseSide2() != 0;
        case 6: return (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        default: return false;
        }
    };

    for (int k : {c.aimButton, c.aimButton2, c.aimButton3, c.aimButton4, c.aimButton5}) {
        if (isPressed(k)) return true;
    }
    return false;
}

bool WhizKidPlugin::shouldRunCrosshair(const WhizConfig& cfg, bool aimDown) const {
    if (cfg.manualModeEnabled) return true;
    if (!cfg.crosshairFinder.enabled) return false;
    // 恢复原逻辑：开启“开镜检测”时仅在 aimDown 运行；关闭时常驻运行。
    return (!cfg.crosshairFinder.scopeCheckEnabled) || aimDown;
}

bool WhizKidPlugin::shouldRunAim(const WhizConfig& cfg, bool aimDown) const {
    if (cfg.manualModeEnabled) {
        return cfg.manualContinuousAim && cfg.aimEnabled && m_enabled.load() && m_isConnected;
    }
    return aimDown && cfg.aimEnabled && m_enabled.load() && m_isConnected;
}

bool WhizKidPlugin::shouldRunRecoil(const WhizConfig& cfg, bool recoilGate, bool hasAimTarget) const {
    if (!cfg.plbRecoil.enabled || !recoilGate) return false;
    if (cfg.simpleRecoilOnlyWhenLocked && !hasAimTarget) return false;
    return true;
}

void WhizKidPlugin::tryPushRecoilCompensation(const WhizConfig& cfg, bool recoilGate, bool hasAimTarget, bool aimWillHandleTarget) {
    if (!shouldRunRecoil(cfg, recoilGate, hasAimTarget)) return;
    // 检测态（有目标）时：若本帧会走瞄准链路注入压枪偏移，则这里不再单独下发位移，避免重复叠加。
    if (hasAimTarget && aimWillHandleTarget) return;
    const bool physicalLeft = monitorMouseLeft() != 0;
    const bool triggerRecoilActive = m_triggerLeftDown;
    const bool useBallistic = cfg.ballisticRecoilUseFile && !cfg.plbRecoilWeaponFile.empty();
    std::pair<int, int> sh;
    if (useBallistic)
        sh = whizPlbRecoilComputeShift(m_plbRecoilRt, cfg.plbRecoil, recoilGate, physicalLeft, triggerRecoilActive,
            hasAimTarget);
    else
        sh = whizSimpleRecoilComputeShift(m_simpleRecoilRt, cfg, recoilGate, physicalLeft, triggerRecoilActive,
            hasAimTarget);
    if (sh.first != 0 || sh.second != 0)
        pushMoveCmd({sh.first, sh.second, static_cast<unsigned long long>(GetTickCount64())});
}

void WhizKidPlugin::updateDeadzoneFromFrame(const WhizConfig& cfgLocal, float cx, float cy,
    const WhizTargetBox* primaryBox, std::chrono::steady_clock::time_point now) {
    bool hit = false;
    if (cfgLocal.deadzone.enabled) {
        if (cfgLocal.deadzone.mode == 0) {
            if (primaryBox && primaryBox->w > 0.0f && primaryBox->h > 0.0f) {
                // 范围模式：与检测框同心的内层轴对齐矩形，宽高各为原框 × range%/100；准星落在内矩形内即命中。
                const float rp = std::clamp(static_cast<float>(cfgLocal.deadzone.rangePercent), 10.0f, 200.0f) / 100.0f;
                const float cx0 = primaryBox->x + primaryBox->w * 0.5f;
                const float cy0 = primaryBox->y + primaryBox->h * 0.5f;
                const float hx = std::max(2.0f, primaryBox->w * 0.5f * rp);
                const float hy = std::max(2.0f, primaryBox->h * 0.5f * rp);
                hit = (std::fabs(cx - cx0) <= hx) && (std::fabs(cy - cy0) <= hy);
            }
        } else if (m_deadzoneTimeArmed) {
            const int elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
                now - m_deadzoneTimeStartAt).count());
            hit = elapsed >= std::max(0, cfgLocal.deadzone.timeDelayMs);
        }
    }
    m_deadzoneActive = hit;
    if (hit) applyAxisMask(true, true);
    else applyAxisMask(false, false);
}

namespace {

static int whizAimButtonIdToVk(int keyId) {
    // UI/配置使用 0..6 的枚举：0无,1左键,2右键,3中键,4侧键1,5侧键2,6Shift
    switch (keyId) {
    case 1: return VK_LBUTTON;
    case 2: return VK_RBUTTON;
    case 3: return VK_MBUTTON;
    case 4: return VK_XBUTTON1;
    case 5: return VK_XBUTTON2;
    case 6: return VK_SHIFT;
    default: return 0;
    }
}

static bool whizIsButtonPressed(const WhizKidPlugin* p, int keyId, WhizDeviceType deviceType) {
    const int vk = whizAimButtonIdToVk(keyId);
    if (vk <= 0) return false;
    if (deviceType == WhizDeviceType::SendInput) {
        return (GetAsyncKeyState(vk) & 0x8000) != 0;
    }
    // 非 SendInput 下，鼠标按键仍优先使用监听状态；其他 VK 回退到系统态
    if (vk == VK_LBUTTON) return p->monitorMouseLeft() != 0;
    if (vk == VK_RBUTTON) return p->monitorMouseRight() != 0;
    if (vk == VK_MBUTTON) return p->monitorMouseMiddle() != 0;
    if (vk == VK_XBUTTON1) return p->monitorMouseSide1() != 0;
    if (vk == VK_XBUTTON2) return p->monitorMouseSide2() != 0;
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

static WhizConfig whizMergeAimButtonParams(const WhizConfig& cfg, int activeButtonId = 0) {
    WhizConfig L = cfg;
    if (!cfg.useUnifiedParams) {
        const int targetButtonId = (activeButtonId >= 1 && activeButtonId <= 6) ? activeButtonId : cfg.aimButton;
        auto bp = cfg.buttonParams.find(targetButtonId);
        if (bp != cfg.buttonParams.end()) {
            const auto& p = bp->second;
            L.pidEnabled = p.pidEnabled;
            L.pidAlgorithm = p.pidAlgorithm;
            L.pX = p.pX;
            L.iX = p.iX;
            L.dX = p.dX;
            L.pY = p.pY;
            L.iY = p.iY;
            L.dY = p.dY;
            L.adaptiveStrength = p.adaptiveStrength;
            L.velocityGain = p.velocityGain;
            L.dynamicThresholdPid = p.dynamicThresholdPid;
            L.diffPredictPid = p.diffPredictPid;
            L.openSourcePid = p.openSourcePid;
            L.maxPixels = p.maxPixels;
            L.aimRangePercent = p.aimRangePercent;
            L.dynamicRangeEnabled = p.dynamicRangeEnabled;
            L.dynamicRangeMaxXPercent = p.dynamicRangeMaxXPercent;
            L.dynamicRangeMaxYPercent = p.dynamicRangeMaxYPercent;
            L.dynamicRangeMinXPercent = p.dynamicRangeMinXPercent;
            L.dynamicRangeMinYPercent = p.dynamicRangeMinYPercent;
            L.dynamicRangeRecoverDelayMs = p.dynamicRangeRecoverDelayMs;
            L.targetStickiness = p.targetStickiness;
            L.plbTrack.targetSwitchCooldownMs = p.targetSwitchCooldownMs;
            L.plbTrack.targetSwitchLeadPercent = p.targetSwitchLeadPercent;
            L.plbTrack.preferNearestCrosshair = p.preferNearestCrosshair;
            L.plbTrack.maxMissFrames = p.maxMissFrames;
            L.plbTrack.keepLockedMiss = p.keepLockedMiss;
            L.plbTrack.minIou = p.minIou;
            L.plbTrack.maxNormDist = p.maxNormDist;
            L.plbTrack.trackBackend = p.trackBackend;
            L.plbTrack.refGenerate = p.refGenerate;
            L.plbTrack.refTerminate = p.refTerminate;
            L.plbTrack.refVxNoise = p.refVxNoise;
            L.plbTrack.refVyNoise = p.refVyNoise;
            L.plbTrack.refWNoise = p.refWNoise;
            L.plbTrack.refHNoise = p.refHNoise;
            L.plbTrack.refRStd = p.refRStd;
            L.lockOnEnabled = p.lockOnEnabled;
            L.lockOnDistance = p.lockOnDistance;
            L.lockOnMultiplier = p.lockOnMultiplier;
            L.debounceEnabled = p.debounceEnabled;
            L.debounceSize = p.debounceSize;
            L.subPixelEnabled = p.subPixelEnabled;
            L.plbTrack.enabled = p.trackEnabled;
            L.complexPid = p.complexPid;
            L.kalman = p.kalman;
            L.delayComp = p.delayComp;
            L.pipeline = p.pipeline;
            L.deadzone = p.deadzone;
            L.humanize = p.humanize;
        }
    }
    return L;
}

static void whizMergeRecoilParamsFromKeyInto(WhizConfig& L, const WhizConfig& cfg, int keyId) {
    if (keyId <= 0 || cfg.useUnifiedRecoilParams) return;
    const auto it = cfg.recoilByButton.find(keyId);
    if (it == cfg.recoilByButton.end()) return;
    const auto& r = it->second;
    L.plbRecoil = r.plbRecoil;
    L.ballisticRecoilUseFile = r.ballisticRecoilUseFile;
    L.plbRecoilWeaponFile = r.plbRecoilWeaponFile;
    L.simpleRecoilTotalPx = r.simpleRecoilTotalPx;
    L.simpleRecoilStartDelayMs = r.simpleRecoilStartDelayMs;
    L.simpleRecoilStepPx = r.simpleRecoilStepPx;
    L.simpleRecoilOnlyWhenLocked = r.simpleRecoilOnlyWhenLocked;
    L.blockYWhileFiring = r.blockYWhileFiring;
    L.blockYDelayMs = r.blockYDelayMs;
    L.aimXOffsetPx = r.aimXOffsetPx;
}

/// 许可 = 当前自瞄激活键或独立扳机键 + 该键自动扳机开关（统一模式：共享 trigger 数值 + 每槽勾选）
static bool whizKeyAllowsTriggerForAimSlot(const WhizConfig& c, int activeAimSlotIdx, int activeAimKeyId,
    int triggerMergeKeyId, int triggerAssistMergeKeyId, bool triggerStandalone) {
    if (c.useUnifiedTriggerParams) {
        if (activeAimSlotIdx < 1 || activeAimSlotIdx > 5) return false;
        if (!c.trigger.enabled) return false;
        return c.triggerUnifiedSlotEnabled[activeAimSlotIdx - 1];
    }
    auto trigOn = [&](int k) -> bool {
        if (k <= 0) return false;
        const auto it = c.triggerByButton.find(k);
        if (it == c.triggerByButton.end()) return c.trigger.enabled;
        return it->second.enabled;
    };
    if (activeAimKeyId > 0)
        return trigOn(activeAimKeyId) || (triggerAssistMergeKeyId > 0 && trigOn(triggerAssistMergeKeyId));
    const int kid = triggerStandalone ? triggerMergeKeyId : 0;
    return trigOn(kid);
}

static void rgbToHsv(unsigned char r, unsigned char g, unsigned char b, float& h, float& s, float& v) {
    float rf = r / 255.0f;
    float gf = g / 255.0f;
    float bf = b / 255.0f;
    float maxv = std::max(rf, std::max(gf, bf));
    float minv = std::min(rf, std::min(gf, bf));
    float delta = maxv - minv;
    v = maxv * 255.0f;
    s = maxv < 1e-6f ? 0.0f : (delta / maxv) * 255.0f;
    if (delta < 1e-6f) { h = 0.0f; return; }
    if (maxv == rf) h = 60.0f * std::fmodf(((gf - bf) / delta), 6.0f);
    else if (maxv == gf) h = 60.0f * (((bf - rf) / delta) + 2.0f);
    else h = 60.0f * (((rf - gf) / delta) + 4.0f);
    if (h < 0.0f) h += 360.0f;
}

static bool matchSegment(const WhizCrosshairFinderConfig::Segment& seg, unsigned char r, unsigned char g, unsigned char b) {
    float h = 0, s = 0, v = 0;
    rgbToHsv(r, g, b, h, s, v);
    return h >= seg.hMin && h <= seg.hMax && s >= seg.sMin && s <= seg.sMax && v >= seg.vMin && v <= seg.vMax;
}

static void whizApplySegmentMaskHsv(const cv::Mat& hsv, const WhizCrosshairFinderConfig::Segment& seg, cv::Mat& outMask) {
    const float hMin = std::clamp(seg.hMin, 0.0f, 360.0f);
    const float hMax = std::clamp(seg.hMax, 0.0f, 360.0f);
    const int sMin = std::clamp(static_cast<int>(std::lround(seg.sMin)), 0, 255);
    const int sMax = std::clamp(static_cast<int>(std::lround(seg.sMax)), 0, 255);
    const int vMin = std::clamp(static_cast<int>(std::lround(seg.vMin)), 0, 255);
    const int vMax = std::clamp(static_cast<int>(std::lround(seg.vMax)), 0, 255);
    auto hToCv = [](float hDeg) -> int {
        return std::clamp(static_cast<int>(std::lround(hDeg * 0.5f)), 0, 179);
    };

    if (hMin <= hMax) {
        cv::inRange(hsv, cv::Scalar(hToCv(hMin), sMin, vMin), cv::Scalar(hToCv(hMax), sMax, vMax), outMask);
        return;
    }

    cv::Mat highMask, lowMask;
    cv::inRange(hsv, cv::Scalar(hToCv(hMin), sMin, vMin), cv::Scalar(179, sMax, vMax), highMask);
    cv::inRange(hsv, cv::Scalar(0, sMin, vMin), cv::Scalar(hToCv(hMax), sMax, vMax), lowMask);
    cv::bitwise_or(highMask, lowMask, outMask);
}

static bool findCrosshairCenter(const WhizCrosshairFinderConfig& cfg, const unsigned char* data, int w, int h, int stride,
    float& outX, float& outY, int* outMatchCount = nullptr) {
    if (!cfg.enabled || cfg.segments.empty() || !data || w <= 0 || h <= 0 || stride <= 0) {
        if (outMatchCount) *outMatchCount = 0;
        return false;
    }

    std::vector<const WhizCrosshairFinderConfig::Segment*> enabledSegs;
    enabledSegs.reserve(cfg.segments.size());
    for (const auto& seg : cfg.segments) {
        if (!seg.enabled) continue;
        enabledSegs.push_back(&seg);
    }
    if (enabledSegs.empty()) {
        if (outMatchCount) *outMatchCount = 0;
        return false;
    }

    const int cx = w / 2;
    const int cy = h / 2;
    const int legacyR = std::max(5, cfg.scanRadius);
    const int rangeX = (cfg.scanRangeX > 0) ? std::clamp(cfg.scanRangeX, 1, 400) : legacyR;
    const int rangeYUp = (cfg.scanRangeYUp > 0) ? std::clamp(cfg.scanRangeYUp, 1, 400) : legacyR;
    const int rangeYDown = (cfg.scanRangeYDown > 0) ? std::clamp(cfg.scanRangeYDown, 1, 400) : legacyR;
    const int xMin = std::max(0, cx - rangeX);
    const int xMax = std::min(w - 1, cx + rangeX);
    const int yMin = std::max(0, cy - rangeYUp);
    const int yMax = std::min(h - 1, cy + rangeYDown);

    const int roiW = xMax - xMin + 1;
    const int roiH = yMax - yMin + 1;
    if (roiW <= 0 || roiH <= 0) {
        if (outMatchCount) *outMatchCount = 0;
        return false;
    }

    cv::Mat bgra(h, w, CV_8UC4, const_cast<unsigned char*>(data), stride);
    cv::Rect roiRect(xMin, yMin, roiW, roiH);
    cv::Mat roiBgra = bgra(roiRect);
    cv::Mat roiBgr, roiHsv;
    cv::cvtColor(roiBgra, roiBgr, cv::COLOR_BGRA2BGR);
    cv::cvtColor(roiBgr, roiHsv, cv::COLOR_BGR2HSV);

    cv::Mat combinedMask(roiH, roiW, CV_8UC1, cv::Scalar(0));
    for (const auto* seg : enabledSegs) {
        cv::Mat segMask;
        whizApplySegmentMaskHsv(roiHsv, *seg, segMask);
        cv::bitwise_or(combinedMask, segMask, combinedMask);
    }

    cv::Moments rawMoments = cv::moments(combinedMask, true);
    const int rawCount = static_cast<int>(rawMoments.m00);
    const double rawSumX = rawMoments.m10;
    const double rawSumY = rawMoments.m01;

    cv::Mat denoised = combinedMask;
    {
        cv::Mat k5 = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));
        cv::morphologyEx(denoised, denoised, cv::MORPH_OPEN, k5);
        cv::morphologyEx(denoised, denoised, cv::MORPH_CLOSE, k5);
    }

    cv::Mat labels, stats, centroids;
    const int componentCount = cv::connectedComponentsWithStats(denoised, labels, stats, centroids, 8, CV_32S);
    int bestLabel = -1;
    int bestArea = 0;
    for (int label = 1; label < componentCount; ++label) {
        const int area = stats.at<int>(label, cv::CC_STAT_AREA);
        if (area > bestArea) {
            bestArea = area;
            bestLabel = label;
        }
    }

    if (bestLabel > 0 && bestArea >= std::max(1, cfg.minMatchPixels)) {
        if (outMatchCount) *outMatchCount = bestArea;
        const double cxComp = centroids.at<double>(bestLabel, 0);
        const double cyComp = centroids.at<double>(bestLabel, 1);
        outX = static_cast<float>(xMin + cxComp);
        outY = static_cast<float>(yMin + cyComp);
        return true;
    }

    // 保底回退：当形态学/连通域链路未命中时，退回原始匹配像素质心，避免“完全无效果”。
    if (rawCount >= std::max(1, cfg.minMatchPixels)) {
        if (outMatchCount) *outMatchCount = rawCount;
        outX = static_cast<float>(xMin + rawSumX / static_cast<double>(rawCount));
        outY = static_cast<float>(yMin + rawSumY / static_cast<double>(rawCount));
        return true;
    }

    if (outMatchCount) *outMatchCount = std::max(bestArea, rawCount);
    return false;
}
} // namespace

void WhizKidPlugin::noteTrigLmbReleasedForMerge() {
    if (!m_trigLmbPhysBeforeInject)
        m_trigSuppressLmbPureMergeUntilClear = true;
}

void WhizKidPlugin::updateTriggerPhysicalButtonPressOrder(const WhizConfig& c) {
    if (c.useUnifiedTriggerParams) return;
    auto lmbDownForMerge = [&]() -> bool {
        const bool raw = whizIsButtonPressed(this, 1, c.deviceType);
        if (!raw) {
            m_trigSuppressLmbPureMergeUntilClear = false;
            return false;
        }
        if (m_trigSuppressLmbPureMergeUntilClear) return false;
        if (m_triggerLeftDown && !m_trigLmbPhysBeforeInject) return false;
        return true;
    };
    for (int i = 1; i <= 6; ++i) {
        const bool down = (i == 1) ? lmbDownForMerge() : whizIsButtonPressed(this, i, c.deviceType);
        if (down && !m_trigPhysPrevDown[i]) {
            m_trigPhysPressOrder.erase(
                std::remove(m_trigPhysPressOrder.begin(), m_trigPhysPressOrder.end(), i), m_trigPhysPressOrder.end());
            m_trigPhysPressOrder.push_back(i);
        }
        if (!down && m_trigPhysPrevDown[i]) {
            m_trigPhysPressOrder.erase(
                std::remove(m_trigPhysPressOrder.begin(), m_trigPhysPressOrder.end(), i), m_trigPhysPressOrder.end());
        }
        m_trigPhysPrevDown[i] = down;
    }
}

int WhizKidPlugin::computeTriggerMergeKeyId(const WhizConfig& c, int activeAimKeyId) {
    if (c.useUnifiedTriggerParams) return 0;
    if (activeAimKeyId >= 1 && activeAimKeyId <= 6) return activeAimKeyId;

    auto lmbDownForMerge = [&]() -> bool {
        const bool raw = whizIsButtonPressed(this, 1, c.deviceType);
        if (!raw) {
            m_trigSuppressLmbPureMergeUntilClear = false;
            return false;
        }
        if (m_trigSuppressLmbPureMergeUntilClear) return false;
        if (m_triggerLeftDown && !m_trigLmbPhysBeforeInject) return false;
        return true;
    };
    auto hasTrigEnabled = [&](int kid) -> bool {
        const auto it = c.triggerByButton.find(kid);
        if (it == c.triggerByButton.end()) return c.trigger.enabled;
        return it->second.enabled;
    };
    auto candidateDown = [&](int kid) -> bool {
        if (kid == 1) {
            if (!lmbDownForMerge()) return false;
            return hasTrigEnabled(1);
        }
        if (!whizIsButtonPressed(this, kid, c.deviceType)) return false;
        return hasTrigEnabled(kid);
    };

    if (c.aimMultiKeyPriorityMode == 2) {
        for (int i = 1; i <= 6; ++i) {
            if (candidateDown(i)) return i;
        }
        return 0;
    }
    if (c.aimMultiKeyPriorityMode == 1) {
        for (int id : m_trigPhysPressOrder) {
            if (candidateDown(id)) return id;
        }
        if (m_trigPhysPressOrder.empty()) {
            for (int i = 1; i <= 6; ++i) {
                if (candidateDown(i)) return i;
            }
        }
        return 0;
    }
    for (auto it = m_trigPhysPressOrder.rbegin(); it != m_trigPhysPressOrder.rend(); ++it) {
        if (candidateDown(*it)) return *it;
    }
    if (m_trigPhysPressOrder.empty()) {
        for (int i = 1; i <= 6; ++i) {
            if (candidateDown(i)) return i;
        }
    }
    return 0;
}

int WhizKidPlugin::computeAssistTriggerMergeKeyId(const WhizConfig& c, int activeAimKeyId) {
    if (c.useUnifiedTriggerParams) return 0;
    if (activeAimKeyId < 1 || activeAimKeyId > 6) return 0;

    auto lmbDownForMerge = [&]() -> bool {
        const bool raw = whizIsButtonPressed(this, 1, c.deviceType);
        if (!raw) {
            m_trigSuppressLmbPureMergeUntilClear = false;
            return false;
        }
        if (m_trigSuppressLmbPureMergeUntilClear) return false;
        if (m_triggerLeftDown && !m_trigLmbPhysBeforeInject) return false;
        return true;
    };
    auto hasTrigEnabled = [&](int kid) -> bool {
        const auto it = c.triggerByButton.find(kid);
        if (it == c.triggerByButton.end()) return c.trigger.enabled;
        return it->second.enabled;
    };
    auto candidateDown = [&](int kid) -> bool {
        if (kid == activeAimKeyId) return false;
        if (kid == 1) {
            if (!lmbDownForMerge()) return false;
            return hasTrigEnabled(1);
        }
        if (!whizIsButtonPressed(this, kid, c.deviceType)) return false;
        return hasTrigEnabled(kid);
    };

    if (c.aimMultiKeyPriorityMode == 2) {
        for (int i = 1; i <= 6; ++i) {
            if (candidateDown(i)) return i;
        }
        return 0;
    }
    if (c.aimMultiKeyPriorityMode == 1) {
        for (int id : m_trigPhysPressOrder) {
            if (candidateDown(id)) return id;
        }
        if (m_trigPhysPressOrder.empty()) {
            for (int i = 1; i <= 6; ++i) {
                if (candidateDown(i)) return i;
            }
        }
        return 0;
    }
    for (auto it = m_trigPhysPressOrder.rbegin(); it != m_trigPhysPressOrder.rend(); ++it) {
        if (candidateDown(*it)) return *it;
    }
    if (m_trigPhysPressOrder.empty()) {
        for (int i = 1; i <= 6; ++i) {
            if (candidateDown(i)) return i;
        }
    }
    return 0;
}

void WhizKidPlugin::onRawFrame(const unsigned char* bgraData, int width, int height, int stride) {
    const auto t0 = std::chrono::steady_clock::now();
    if (!bgraData || width <= 0 || height <= 0 || stride <= 0) return;
    const int bytes = height * stride;
    {
        std::lock_guard<std::mutex> lk(m_rawMutex);
        m_latestFrameBGRA.resize(bytes);
        memcpy(m_latestFrameBGRA.data(), bgraData, static_cast<size_t>(bytes));
        m_rawW = width;
        m_rawH = height;
        m_rawStride = stride;
    }
    const auto t1 = std::chrono::steady_clock::now();
    m_perfOnRawTotalUs += std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
    m_perfOnRawSamples++;
}

void WhizKidPlugin::crosshairWorkerMain() {
    while (m_threadsRunning.load()) {
        WhizCrosshairTask task;
        {
            std::unique_lock<std::mutex> lk(m_crosshairMutex);
            m_crosshairCv.wait_for(lk, std::chrono::milliseconds(30), [&]() {
                return !m_threadsRunning.load() || !m_crosshairQueue.empty();
                });
            if (!m_threadsRunning.load()) break;
            if (m_crosshairQueue.empty()) continue;
            task = std::move(m_crosshairQueue.back());
            m_crosshairQueue.clear();
        }

        float fx = 0.0f, fy = 0.0f;
        int matchCount = 0;
        bool found = false;
        if (!task.bgra.empty()) {
            found = findCrosshairCenter(task.cfg, task.bgra.data(), task.w, task.h, task.stride, fx, fy, &matchCount);
        }
        if (found && task.w > 0 && task.h > 0 && task.frameW > 0 && task.frameH > 0) {
            const float mappedX = fx * (static_cast<float>(task.frameW) / static_cast<float>(task.w));
            const float mappedY = fy * (static_cast<float>(task.frameH) / static_cast<float>(task.h));
            std::lock_guard<std::mutex> lk(m_crosshairMutex);
            m_crosshairWorkerFound = true;
            m_crosshairWorkerX = mappedX;
            m_crosshairWorkerY = mappedY;
            m_crosshairWorkerAt = std::chrono::steady_clock::now();
        }
    }
}

void WhizKidPlugin::processDetections(const cv::Mat& frame, const std::vector<DetectionResult>& detections) {
    if (!m_pipeline || !canRunCoreFeatures()) {
        m_autoFlashWanted.store(false, std::memory_order_relaxed);
        applyAxisMask(false, false);
        return;
    }

    // 每帧先清空一次自动爆闪意图，只有本帧逻辑明确满足条件才会重新置 true，避免残留状态导致持续连点。
    m_autoFlashWanted.store(false, std::memory_order_relaxed);
    m_macroHasValidTargets = false;

    const bool delDown = (GetAsyncKeyState(VK_DELETE) & 0x8000) != 0;
    if (delDown && !m_delKeyWasDown) {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        m_cfg.aimEnabled = !m_cfg.aimEnabled;
    }
    m_delKeyWasDown = delDown;

    WhizConfig cfg;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    if (cfg.manualModeEnabled) {
        // 手搓模式：强制统一参数 + 强制持续找色（取消开镜判断）
        cfg.useUnifiedParams = true;
        cfg.useUnifiedTriggerParams = true;
        cfg.useUnifiedMacroParams = true;
        cfg.useUnifiedRecoilParams = true;
        cfg.crosshairFinder.enabled = true;
        cfg.crosshairFinder.scopeCheckEnabled = false;
    }
    updateTriggerPhysicalButtonPressOrder(cfg);

    const bool aimDown = isAnyAimDown(cfg);
    const int aimSlots[5] = {cfg.aimButton, cfg.aimButton2, cfg.aimButton3, cfg.aimButton4, cfg.aimButton5};
    const auto activeAimSlotIndex = [&](const WhizConfig& c) -> int {
        // 1..5 表示 aimButton..aimButton5；0 表示未按下
        const int ks[] = {c.aimButton, c.aimButton2, c.aimButton3, c.aimButton4, c.aimButton5};
        bool down[5] = {false, false, false, false, false};
        for (int i = 0; i < 5; ++i) {
            down[i] = ks[i] > 0 && whizIsButtonPressed(this, ks[i], c.deviceType);
        }

        // 多键优先级：0=最后按下，1=最先按下，2=列表顺序(1->5)
        static bool s_prevDown[5] = {false, false, false, false, false};
        static std::deque<int> s_pressOrder; // 元素为 1..5，按按下时间从早到晚

        for (int i = 0; i < 5; ++i) {
            if (down[i] && !s_prevDown[i]) {
                const int id = i + 1;
                s_pressOrder.erase(std::remove(s_pressOrder.begin(), s_pressOrder.end(), id), s_pressOrder.end());
                s_pressOrder.push_back(id);
            }
        }
        for (int i = 0; i < 5; ++i) {
            if (!down[i] && s_prevDown[i]) {
                const int id = i + 1;
                s_pressOrder.erase(std::remove(s_pressOrder.begin(), s_pressOrder.end(), id), s_pressOrder.end());
            }
            s_prevDown[i] = down[i];
        }

        if (c.aimMultiKeyPriorityMode == 2) {
            for (int i = 0; i < 5; ++i) if (down[i]) return i + 1;
            return 0;
        }
        if (c.aimMultiKeyPriorityMode == 1) {
            for (int id : s_pressOrder) {
                const int idx = id - 1;
                if (idx >= 0 && idx < 5 && down[idx]) return id;
            }
            return 0;
        }
        // 默认：最后按下优先
        for (auto it = s_pressOrder.rbegin(); it != s_pressOrder.rend(); ++it) {
            const int id = *it;
            const int idx = id - 1;
            if (idx >= 0 && idx < 5 && down[idx]) return id;
        }
        return 0;
    };
    const int activeAimSlotIdx = cfg.manualModeEnabled ? 1 : activeAimSlotIndex(cfg);
    const int activeAimKeyId = (activeAimSlotIdx >= 1 && activeAimSlotIdx <= 5) ? aimSlots[activeAimSlotIdx - 1] : 0;
    WhizConfig cfgLocal = whizMergeAimButtonParams(cfg, activeAimKeyId);
    if (activeAimKeyId > 0) {
        whizMergeRecoilParamsFromKeyInto(cfgLocal, cfg, activeAimKeyId);
        if (!cfg.useUnifiedMacroParams) {
            auto it = cfg.macroByButton.find(activeAimKeyId);
            if (it != cfg.macroByButton.end()) cfgLocal.macro = it->second;
        }
    }
    const int triggerMergeKeyId = computeTriggerMergeKeyId(cfg, activeAimKeyId);
    int triggerAssistMergeKeyId = 0;
    int triggerParamKeyId = triggerMergeKeyId;
    if (!cfg.useUnifiedTriggerParams && activeAimKeyId >= 1 && activeAimKeyId <= 6) {
        triggerAssistMergeKeyId = computeAssistTriggerMergeKeyId(cfg, activeAimKeyId);
        auto trigOnParam = [&](int k) -> bool {
            if (k <= 0) return false;
            const auto it = cfg.triggerByButton.find(k);
            if (it == cfg.triggerByButton.end()) return cfg.trigger.enabled;
            return it->second.enabled;
        };
        // 自瞄键与辅助键都开扳机时：优先用自瞄键参数；仅当自瞄键未开扳机时才用辅助键（如先按住中键再按自瞄）。
        if (trigOnParam(activeAimKeyId))
            triggerParamKeyId = activeAimKeyId;
        else if (triggerAssistMergeKeyId > 0 && trigOnParam(triggerAssistMergeKeyId))
            triggerParamKeyId = triggerAssistMergeKeyId;
    }
    if (!cfg.useUnifiedTriggerParams && triggerParamKeyId > 0) {
        const auto it = cfg.triggerByButton.find(triggerParamKeyId);
        if (it != cfg.triggerByButton.end()) cfgLocal.trigger = it->second;
    }
    // 纯扳机路径：无自瞄激活键时，压枪参数与 triggerMergeKeyId 对应键一致
    if (activeAimKeyId == 0) whizMergeRecoilParamsFromKeyInto(cfgLocal, cfg, triggerMergeKeyId);
    const bool runFullAimHotkeyGate = shouldRunAim(cfg, aimDown);
    // 独立扳机：未按自瞄槽位时，任意启用扳机的键(含左键)可纯扳机；左键合并见 computeTriggerMergeKeyId（避免自动开火回授误当「仍按住」）。
    const bool triggerStandalone = !cfg.manualModeEnabled && !runFullAimHotkeyGate && cfg.aimEnabled && m_enabled.load() && m_isConnected
        && !cfg.useUnifiedTriggerParams && triggerMergeKeyId > 0;
    bool trigGate = aimDown || triggerStandalone;
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_lastMergedTriggerForOverlay = cfgLocal.trigger;
    }
    if (!trigGate) {
        m_deadzoneTimeArmed = false;
        m_deadzoneActive = false;
        applyAxisMask(false, false);
    }
    // 扳机开火固定为设备左键；独立参数按自瞄激活键或仅扳机键从 triggerByButton 合并。

    float cx = static_cast<float>(frame.cols) * 0.5f;
    float cy = static_cast<float>(frame.rows) * 0.5f;
    bool crosshairFoundThisFrame = false;

    // VTX 对齐：找色门控口径以“自瞄 AimKey 是否按下”为准（scopeCheckEnabled 时）。
    const bool runCrosshairFinder = shouldRunCrosshair(cfg, trigGate);
    if (runCrosshairFinder) {
        WhizCrosshairTask task;
        {
            std::lock_guard<std::mutex> lk(m_rawMutex);
            if (!m_latestFrameBGRA.empty() && m_rawW > 0 && m_rawH > 0 && m_rawStride > 0) {
                task.bgra = m_latestFrameBGRA;
                task.w = m_rawW;
                task.h = m_rawH;
                task.stride = m_rawStride;
                task.frameW = frame.cols;
                task.frameH = frame.rows;
                task.cfg = cfg.crosshairFinder;
            }
        }
        if (!task.bgra.empty()) {
            // VTX 对齐：在 OnDetections 回调内同步 Find（无后台线程/结果新鲜度门槛）。
            float fx = 0.0f, fy = 0.0f;
            int matchCount = 0;
            const bool found = findCrosshairCenter(task.cfg, task.bgra.data(),
                task.w, task.h, task.stride, fx, fy, &matchCount);
            if (found && task.w > 0 && task.h > 0 && task.frameW > 0 && task.frameH > 0) {
                const float mappedX = fx * (static_cast<float>(task.frameW) / static_cast<float>(task.w));
                const float mappedY = fy * (static_cast<float>(task.frameH) / static_cast<float>(task.h));
                // VTX 对齐：Find 成功即更新 cx/cy；失败保持帧中心。
                cx = mappedX;
                cy = mappedY;
                crosshairFoundThisFrame = true;
            }
        }
    }
    ++m_aimLogicFrameSeq;
    int rawWCopy = 0;
    {
        std::lock_guard<std::mutex> rk(m_rawMutex);
        rawWCopy = m_rawW;
    }
    float scanHalfWDet = 0.f;
    float scanHalfHUpDet = 0.f;
    float scanHalfHDownDet = 0.f;
    if (cfg.crosshairFinder.enabled && rawWCopy > 0 && frame.cols > 0) {
        const float detScale = (static_cast<float>(frame.cols) / static_cast<float>(rawWCopy));
        const int legacyR = std::max(5, cfg.crosshairFinder.scanRadius);
        const int rangeX = (cfg.crosshairFinder.scanRangeX > 0) ? cfg.crosshairFinder.scanRangeX : legacyR;
        const int rangeYUp = (cfg.crosshairFinder.scanRangeYUp > 0) ? cfg.crosshairFinder.scanRangeYUp : legacyR;
        const int rangeYDown = (cfg.crosshairFinder.scanRangeYDown > 0) ? cfg.crosshairFinder.scanRangeYDown : legacyR;
        scanHalfWDet = static_cast<float>(rangeX) * detScale;
        scanHalfHUpDet = static_cast<float>(rangeYUp) * detScale;
        scanHalfHDownDet = static_cast<float>(rangeYDown) * detScale;
    }
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_lastAimBaseX = cx;
        m_lastAimBaseY = cy;
        m_crosshairFound = crosshairFoundThisFrame;
        m_overlayTriggerBoxValid = false;
        m_overlayTriggerBox = {};
        m_overlayTriggerAimX = 0.0f;
        m_overlayTriggerAimY = 0.0f;
        m_frameW = frame.cols;
        m_frameH = frame.rows;
        m_overlayCrosshairScanHalfWDet = scanHalfWDet;
        m_overlayCrosshairScanHalfHUpDet = scanHalfHUpDet;
        m_overlayCrosshairScanHalfHDownDet = scanHalfHDownDet;
    }

    const bool manualColorGatePassed =
        (!cfg.manualModeEnabled) || (!cfg.manualRequireCrosshairHit) || crosshairFoundThisFrame;
    const bool runFullAim = runFullAimHotkeyGate && manualColorGatePassed;
    if (cfg.manualModeEnabled) {
        trigGate = trigGate && manualColorGatePassed;
    }
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_lastTriggerGateForOverlay = trigGate;
    }

    if (!runFullAim && !triggerStandalone) {
        // 非手搓模式：压枪跟随开火键/左键（物理左键 + 自动扳机注入左键），不再依赖自瞄热键。
        // 压枪目标判断开启时：仅在检测结果非空时压；关闭时：无目标也可压。
        if (!cfg.manualModeEnabled && cfgLocal.plbRecoil.enabled) {
            const bool physicalPl = monitorMouseLeft() != 0;
            const bool logicalFireDown = physicalPl || m_triggerLeftDown;
            const bool recoilGate = logicalFireDown;
            const bool hasAimTarget = !detections.empty();
            tryPushRecoilCompensation(cfgLocal, recoilGate, hasAimTarget, /*aimWillHandleTarget=*/false);
        }
        // 提前返回前做扳机清理：避免瞄准键已抬起时，软件左键点射仍保持按下。
        if (!aimDown && !triggerStandalone && m_triggerLeftDown) {
            deviceMouseButtonVk(VK_LBUTTON, false);
            noteTrigLmbReleasedForMerge();
            m_triggerLeftDown = false;
        }
        // 仅当未在开火（含自动扳机注入）时重置压枪运行态，避免按住左键时被每帧清零。
        {
            const bool physicalPl = monitorMouseLeft() != 0;
            const bool logicalFireDown = physicalPl || m_triggerLeftDown;
            if (!logicalFireDown) {
                whizPlbRecoilResetRuntime(m_plbRecoilRt);
                whizSimpleRecoilResetRuntime(m_simpleRecoilRt);
            }
        }
        if (!aimDown) {
            m_hasAimPressTime = false;
            m_currentAimDelayMs = 0;
        }
        m_aimKeyWasDown = aimDown;
        m_deadzoneTimeArmed = false;
        m_humanizeActive = false;
        m_deadzoneActive = false;
        applyAxisMask(false, false);
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_lastAimResult = {};
        m_frameW = frame.cols;
        m_frameH = frame.rows;
        m_lastTriggerGateForOverlay = false;
        return;
    }

    const bool prevAimKeyDown = m_aimKeyWasDown;
    if (aimDown && !m_aimKeyWasDown) {
        m_hasAimPressTime = true;
        m_aimPressTime = std::chrono::steady_clock::now();
        int jitter = 0;
        if (cfg.dynamicDelayEnabled) {
            const int mag = std::uniform_int_distribution<int>(1, 10)(m_rng);
            const int sign = std::uniform_int_distribution<int>(0, 1)(m_rng) ? 1 : -1;
            jitter = sign * mag;
        }
        m_currentAimDelayMs = std::max(0, cfg.aimDelayMs + jitter);
    }
    if (!aimDown) {
        m_hasAimPressTime = false;
        m_currentAimDelayMs = 0;
    }
    m_aimKeyWasDown = aimDown;
    if (!aimDown && !triggerStandalone) {
        m_perfLogWindowStart = std::chrono::steady_clock::time_point{};
        m_perfFrames = 0;
        m_perfReuseHits = 0;
        m_perfAimTotalUs = 0;
        if (m_macroAdsDown) {
            deviceMouseButtonVk(VK_RBUTTON, false);
            m_macroAdsDown = false;
        }
        if (m_macroFlashDown) {
            const int rvk = std::clamp(m_macroFlashVkDown, 1, 255);
            if (rvk == VK_LBUTTON || rvk == VK_RBUTTON || rvk == VK_MBUTTON || rvk == VK_XBUTTON1 || rvk == VK_XBUTTON2)
                deviceMouseButtonVk(rvk, false);
            else
                deviceKeyboardVk(rvk, false);
            m_macroFlashDown = false;
            m_macroFlashVkDown = 0;
        }
        m_prevPhysLeft = false;
        m_prevLogicalFireDown = false;
        if (m_triggerLeftDown) {
            deviceMouseButtonVk(VK_LBUTTON, false);
            noteTrigLmbReleasedForMerge();
            m_triggerLeftDown = false;
        }
        m_triggerRangeLatched = false;
        m_triggerPreDelayDone = false;
        m_triggerPreDelayMsEffective = 0;
        m_triggerToggleDownUp = true;
        m_triggerHasReleasedOnce = false;
        m_triggerLastTick = {};
        m_trigAutoProcessedSeq = 0;
        m_macroFlashUsedThisAimPress = false;
        m_plbTracker.reset();
        m_refMotTracker.reset();
        whizPlbRecoilResetRuntime(m_plbRecoilRt);
        whizSimpleRecoilResetRuntime(m_simpleRecoilRt);
        m_hasAimPipelineDt = false;
        m_deadzoneTimeArmed = false;
        m_humanizeActive = false;
        m_deadzoneActive = false;
        applyAxisMask(false, false);
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayTriggerInTrig = false;
            m_overlayTriggerPhase = cfgLocal.trigger.enabled ? kTrigUiIdle : kTrigUiOff;
        }
        return;
    }

    auto finalizeTriggerMacro = [&]() {
        if (!runFullAim && !triggerStandalone) return;
        WhizConfig cm;
        {
            std::lock_guard<std::mutex> lk(m_cfgMutex);
            cm = m_cfg;
        }
        if (cm.manualModeEnabled) {
            cm.useUnifiedParams = true;
            cm.useUnifiedTriggerParams = true;
            cm.useUnifiedMacroParams = true;
            cm.useUnifiedRecoilParams = true;
            cm.crosshairFinder.enabled = true;
            cm.crosshairFinder.scopeCheckEnabled = false;
        }
        // 与 cfgLocal 一致：多键自瞄时用当前激活键合并 per-button 宏/扳机，避免独立宏参数只在一半逻辑里生效。
        WhizConfig cmLocal = whizMergeAimButtonParams(cm, activeAimKeyId);
        if (activeAimKeyId > 0) {
            if (!cm.useUnifiedMacroParams) {
                auto it = cm.macroByButton.find(activeAimKeyId);
                if (it != cm.macroByButton.end()) cmLocal.macro = it->second;
            }
        }
        if (!cm.useUnifiedTriggerParams && triggerParamKeyId > 0) {
            const auto it = cm.triggerByButton.find(triggerParamKeyId);
            if (it != cm.triggerByButton.end()) cmLocal.trigger = it->second;
        }
        const bool keyAllowsTrig = cm.manualModeEnabled ? true : whizKeyAllowsTriggerForAimSlot(cm, activeAimSlotIdx, activeAimKeyId, triggerMergeKeyId,
            triggerAssistMergeKeyId, triggerStandalone);
        const bool pl = monitorMouseLeft() != 0;
        runTriggerMacroLogic(cmLocal, aimDown, keyAllowsTrig, cx, cy, frame.cols, frame.rows,
            crosshairFoundThisFrame);
        const bool logicalFireDown = pl || m_triggerLeftDown;
        const bool fireStartEdge = logicalFireDown && !m_prevLogicalFireDown;
        if (cmLocal.macro.stopEnabled && fireStartEdge && (!cmLocal.manualModeEnabled || crosshairFoundThisFrame)) {
            const bool w = (GetAsyncKeyState('W') & 0x8000) != 0;
            const bool a = (GetAsyncKeyState('A') & 0x8000) != 0;
            const bool s = (GetAsyncKeyState('S') & 0x8000) != 0;
            const bool d = (GetAsyncKeyState('D') & 0x8000) != 0;
            if (w) {
                deviceKeyboardVk('W', false);
                deviceKeyboardVk('S', true);
                deviceKeyboardVk('S', false);
            }
            if (s) {
                deviceKeyboardVk('S', false);
                deviceKeyboardVk('W', true);
                deviceKeyboardVk('W', false);
            }
            if (a) {
                deviceKeyboardVk('A', false);
                deviceKeyboardVk('D', true);
                deviceKeyboardVk('D', false);
            }
            if (d) {
                deviceKeyboardVk('D', false);
                deviceKeyboardVk('A', true);
                deviceKeyboardVk('A', false);
            }
        }
        if (fireStartEdge) m_physLeftDownTime = std::chrono::steady_clock::now();
        m_prevLogicalFireDown = logicalFireDown;
        m_prevPhysLeft = pl;
    };

    if (aimDown && !prevAimKeyDown) m_macroFlashUsedThisAimPress = false;

    if (m_hasAimPressTime) {
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_aimPressTime).count();
        if (elapsed < m_currentAimDelayMs) {
            finalizeTriggerMacro();
            WhizConfig dzCfg = cfgLocal;
            if (cfg.manualModeEnabled && !(runFullAim && cfg.manualContinuousAim && crosshairFoundThisFrame)) {
                dzCfg.deadzone.enabled = false;
            }
            updateDeadzoneFromFrame(dzCfg, cx, cy, nullptr, std::chrono::steady_clock::now());
            return;
        }
    }

    const auto aimStepStart = std::chrono::steady_clock::now();
    // 时间模式：自瞄开始 = 按下自瞄键且已过瞄准延迟后的首帧起算；与是否有目标框无关。
    if (runFullAim && aimDown) {
        if (!m_deadzoneTimeArmed) {
            m_deadzoneTimeArmed = true;
            m_deadzoneTimeStartAt = aimStepStart;
        }
    } else if (!aimDown) {
        m_deadzoneTimeArmed = false;
    }

    if (detections.empty()) {
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_lastAimResult = {};
        }
        const bool physicalPl = monitorMouseLeft() != 0;
        const bool logicalFireDown = physicalPl || m_triggerLeftDown;
        finalizeTriggerMacro();
        const bool recoilGate = cfg.manualModeEnabled ? (trigGate && cfg.manualRecoil && m_triggerLeftDown) : logicalFireDown;
        tryPushRecoilCompensation(cfgLocal, recoilGate, false, false);
        WhizConfig dzCfg = cfgLocal;
        if (cfg.manualModeEnabled && !(runFullAim && cfg.manualContinuousAim && crosshairFoundThisFrame)) {
            dzCfg.deadzone.enabled = false;
        }
        updateDeadzoneFromFrame(dzCfg, cx, cy, nullptr, std::chrono::steady_clock::now());
        return;
    }

    const auto modelIt = cfg.modelClassConfigs.find(cfg.currentModelName);
    const auto& classMap = (modelIt != cfg.modelClassConfigs.end()) ? modelIt->second : cfg.modelClassConfigs["default"];

    auto tierForClass = [&](int classId) -> int {
        if (cfg.priorityClassId >= 0 && classId == cfg.priorityClassId) return 0;
        if (cfg.lagClassId >= 0 && classId == cfg.lagClassId) return 1;
        if (cfg.otherClassId >= 0 && classId == cfg.otherClassId) return 2;
        return 99;
    };

    auto targetLocForClass = [&](int classId) -> float {
        if (cfg.priorityClassId >= 0 && classId == cfg.priorityClassId) return (cfg.priorityYMin + cfg.priorityYMax) * 0.5f;
        if (cfg.lagClassId >= 0 && classId == cfg.lagClassId) return (cfg.lagYMin + cfg.lagYMax) * 0.5f;
        if (cfg.otherClassId >= 0 && classId == cfg.otherClassId) return (cfg.otherYMin + cfg.otherYMax) * 0.5f;
        return std::clamp((cfg.otherYMin + cfg.otherYMax) * 0.5f, 0.0f, 1.0f);
    };

    auto minConfForClass = [&](int classId) -> float {
        if (classId == cfg.priorityClassId) return std::clamp(cfg.priorityMinConf, 0.0f, 1.0f);
        if (classId == cfg.lagClassId) return std::clamp(cfg.lagMinConf, 0.0f, 1.0f);
        if (classId == cfg.otherClassId) return std::clamp(cfg.otherMinConf, 0.0f, 1.0f);
        return 0.0f;
    };

    int bestTier = 99;
    for (const auto& d : detections) {
        bool enabled = true;
        bool keyOk = true;
        auto cIt = classMap.find(d.classId);
        if (cIt != classMap.end()) {
            const auto& cc = cIt->second;
            enabled = cc.enabled;
            const bool legacySingleButtonMask =
                cc.enableForButton1 && !cc.enableForButton2 && !cc.enableForButton3 && !cc.enableForButton4 && !cc.enableForButton5;
            if (activeAimSlotIdx == 1) keyOk = cc.enableForButton1;
            else if (activeAimSlotIdx == 2) keyOk = cc.enableForButton2 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 3) keyOk = cc.enableForButton3 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 4) keyOk = cc.enableForButton4 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 5) keyOk = cc.enableForButton5 || legacySingleButtonMask;
            else keyOk = true;
        }
        if (!enabled || !keyOk) continue;
        if (d.confidence < minConfForClass(d.classId)) continue;
        bestTier = std::min(bestTier, tierForClass(d.classId));
    }
    if (bestTier == 99) {
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_lastAimResult = {};
            m_overlayTier = 0;
            m_overlayHeadFreezeActive = false;
            m_overlayHeadFreezeRemainMs = 0;
        }
        const bool physicalPl = monitorMouseLeft() != 0;
        const bool logicalFireDown = physicalPl || m_triggerLeftDown;
        finalizeTriggerMacro();
        {
            const bool recoilGate = cfg.manualModeEnabled ? (trigGate && cfg.manualRecoil && m_triggerLeftDown) : logicalFireDown;
            tryPushRecoilCompensation(cfgLocal, recoilGate, false, false);
        }
        {
            WhizConfig dzCfg = cfgLocal;
            if (cfg.manualModeEnabled && !(runFullAim && cfg.manualContinuousAim && crosshairFoundThisFrame)) {
                dzCfg.deadzone.enabled = false;
            }
            updateDeadzoneFromFrame(dzCfg, cx, cy, nullptr, std::chrono::steady_clock::now());
        }
        return;
    }

    std::vector<WhizTargetBox> boxes;
    boxes.reserve(detections.size());
    std::vector<std::pair<float, float>> lagCenters;
    lagCenters.reserve(detections.size());
    bool hasPriorityThisFrame = false;
    float priPointX = 0.0f;
    float priPointY = 0.0f;

    auto pickLagNearest = [](const std::vector<std::pair<float, float>>& cents, float px, float py) -> std::pair<float, float> {
        float bestD2 = 1.0e30f;
        float ox = 0.0f;
        float oy = 0.0f;
        for (const auto& c : cents) {
            const float dx = c.first - px;
            const float dy = c.second - py;
            const float d2 = dx * dx + dy * dy;
            if (d2 < bestD2) {
                bestD2 = d2;
                ox = c.first;
                oy = c.second;
            }
        }
        return {ox, oy};
    };

    for (const auto& d : detections) {
        bool enabled = true;
        bool keyOk = true;
        auto cIt = classMap.find(d.classId);
        if (cIt != classMap.end()) {
            const auto& cc = cIt->second;
            enabled = cc.enabled;
            const bool legacySingleButtonMask =
                cc.enableForButton1 && !cc.enableForButton2 && !cc.enableForButton3 && !cc.enableForButton4 && !cc.enableForButton5;
            if (activeAimSlotIdx == 1) keyOk = cc.enableForButton1;
            else if (activeAimSlotIdx == 2) keyOk = cc.enableForButton2 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 3) keyOk = cc.enableForButton3 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 4) keyOk = cc.enableForButton4 || legacySingleButtonMask;
            else if (activeAimSlotIdx == 5) keyOk = cc.enableForButton5 || legacySingleButtonMask;
            else keyOk = true;
        }
        if (!enabled || !keyOk) continue;
        if (d.confidence < minConfForClass(d.classId)) continue;

        if (d.classId == cfg.lagClassId) {
            lagCenters.push_back({d.x + d.width * 0.5f, d.y + d.height * 0.5f});
        }

        if (tierForClass(d.classId) != bestTier) continue;
        WhizTargetBox box{d.x, d.y, d.width, d.height, d.classId, d.confidence};
        boxes.push_back(box);
        if (d.classId == cfg.priorityClassId && !hasPriorityThisFrame) {
            const float yLoc = std::clamp((cfg.priorityYMin + cfg.priorityYMax) * 0.5f, 0.0f, 1.0f);
            priPointX = box.x + box.w * 0.5f;
            priPointY = box.y + box.h * yLoc;
            hasPriorityThisFrame = true;
        }
    }

    const bool hasLagThisFrame = !lagCenters.empty();
    const int lagCount = static_cast<int>(lagCenters.size());

    if (hasLagThisFrame) {
        float refX = 0.0f;
        float refY = 0.0f;
        if (hasPriorityThisFrame) {
            refX = priPointX;
            refY = priPointY;
        } else if (m_hasLastPriorityPoint) {
            refX = m_lastPriorityPointX;
            refY = m_lastPriorityPointY;
        } else {
            for (const auto& c : lagCenters) {
                refX += c.first;
                refY += c.second;
            }
            refX /= static_cast<float>(lagCount);
            refY /= static_cast<float>(lagCount);
        }
        const auto paired = pickLagNearest(lagCenters, refX, refY);
        m_hasLastLagCenter = true;
        m_lastLagCenterX = paired.first;
        m_lastLagCenterY = paired.second;
    }
    if (hasPriorityThisFrame) {
        m_hasLastPriorityPoint = true;
        m_lastPriorityPointX = priPointX;
        m_lastPriorityPointY = priPointY;
        m_lastPrioritySeenAt = std::chrono::steady_clock::now();
    }
    if (hasPriorityThisFrame && hasLagThisFrame && cfg.priorityClassId >= 0 && cfg.lagClassId >= 0) {
        const auto pairedLag = pickLagNearest(lagCenters, priPointX, priPointY);
        m_headLagOffsetX = priPointX - pairedLag.first;
        m_headLagOffsetY = priPointY - pairedLag.second;
        m_hasHeadLagOffset = true;
    }

    bool freezeActive = false;
    int freezeRemainMs = 0;
    bool headFreezeSynthetic = false;

    const auto nowFreeze = std::chrono::steady_clock::now();
    const int freezeMs = std::clamp(cfg.headFreezeMs, 0, 2000);
    const auto freezeDur = std::chrono::milliseconds(freezeMs);
    const int elapsedFreezeMs =
        static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(nowFreeze - m_lastPrioritySeenAt).count());
    const bool inFreezeWindow =
        freezeMs > 0 && m_hasLastPriorityPoint && (nowFreeze - m_lastPrioritySeenAt) <= freezeDur;
    const bool lagVisibleNow = hasLagThisFrame;
    float curLagCx = 0.0f;
    float curLagCy = 0.0f;
    if (lagVisibleNow && m_hasLastPriorityPoint) {
        const auto curPaired = pickLagNearest(lagCenters, m_lastPriorityPointX, m_lastPriorityPointY);
        curLagCx = curPaired.first;
        curLagCy = curPaired.second;
    }

    // 头部冻结跟随：当头框短暂消失但身体(lag)仍在时，用「上一帧头-身偏移」合成一个临时目标点。
    // 若 lag 假阳性/偏移漂移过大，会出现“扯空气”。这里增加偏移上限与越界保护，宁可停跟随也不拉偏。
    const float frameMin = static_cast<float>(std::max(1, std::min(frame.cols, frame.rows)));
    const float maxHeadOffsetPx = std::max(30.0f, frameMin * 0.35f);
    const float headOffsetMag = std::sqrt(m_headLagOffsetX * m_headLagOffsetX + m_headLagOffsetY * m_headLagOffsetY);
    const bool headOffsetSane = !std::isnan(headOffsetMag) && headOffsetMag <= maxHeadOffsetPx;

    bool headFollowPointSane = false;
    float followVx = 0.0f;
    float followVy = 0.0f;
    if (!hasPriorityThisFrame && lagVisibleNow && inFreezeWindow && m_hasHeadLagOffset && cfg.priorityClassId >= 0 && headOffsetSane) {
        followVx = curLagCx + m_headLagOffsetX;
        followVy = curLagCy + m_headLagOffsetY;
        // 留少量边界，避免贴边抖动
        const float margin = 2.0f;
        headFollowPointSane =
            !std::isnan(followVx) && !std::isnan(followVy) &&
            followVx >= margin && followVx <= static_cast<float>(frame.cols) - margin &&
            followVy >= margin && followVy <= static_cast<float>(frame.rows) - margin;
    }

    const bool canHeadFreezeFollow = !hasPriorityThisFrame && lagVisibleNow && inFreezeWindow && m_hasHeadLagOffset
        && cfg.priorityClassId >= 0 && headOffsetSane && headFollowPointSane;

    if (canHeadFreezeFollow) {
        freezeActive = true;
        headFreezeSynthetic = true;
        freezeRemainMs = std::max(0, freezeMs - elapsedFreezeMs);
        const float vx = followVx;
        const float vy = followVy;
        const float yLoc = std::clamp((cfg.priorityYMin + cfg.priorityYMax) * 0.5f, 0.0f, 1.0f);
        WhizTargetBox fb;
        fb.classId = cfg.priorityClassId;
        fb.w = 8.0f;
        fb.h = 8.0f;
        fb.x = vx - fb.w * 0.5f;
        fb.y = vy - fb.h * yLoc;
        fb.score = 1.0f;
        boxes.clear();
        boxes.push_back(fb);
    } else if (boxes.empty()) {
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_lastAimResult = {};
            m_overlayTier = bestTier + 1;
            m_overlayHeadFreezeActive = false;
            m_overlayHeadFreezeRemainMs = 0;
        }
        const bool physicalPl = monitorMouseLeft() != 0;
        const bool logicalFireDown = physicalPl || m_triggerLeftDown;
        finalizeTriggerMacro();
        {
            const bool recoilGate = cfg.manualModeEnabled ? (trigGate && cfg.manualRecoil && m_triggerLeftDown) : logicalFireDown;
            tryPushRecoilCompensation(cfgLocal, recoilGate, false, false);
        }
        {
            WhizConfig dzCfg = cfgLocal;
            if (cfg.manualModeEnabled && !(runFullAim && cfg.manualContinuousAim && crosshairFoundThisFrame)) {
                dzCfg.deadzone.enabled = false;
            }
            updateDeadzoneFromFrame(dzCfg, cx, cy, nullptr, std::chrono::steady_clock::now());
        }
        return;
    }

    const int trackConfTier = headFreezeSynthetic ? 0 : bestTier;
    const int overlayTierDisplay = headFreezeSynthetic ? 1 : (bestTier + 1);
    std::vector<int> indices(boxes.size());
    for (size_t i = 0; i < boxes.size(); ++i) indices[i] = static_cast<int>(i);

    std::vector<WhizTargetBox> boxesUse = boxes;
    std::vector<int> indicesUse = indices;


    // 跟踪筛选范围与动态范围联动：优先使用上一帧 pipeline 回传的实时范围（X/Y取平均）
    float trackerRangePercent = static_cast<float>(std::clamp(cfgLocal.aimRangePercent, 10, 100));
    if (cfgLocal.dynamicRangeEnabled) {
        float rx = 0.0f, ry = 0.0f;
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            const WhizAimResult prevAimResult = m_lastAimResult;
            rx = prevAimResult.aimRangePctX;
            ry = prevAimResult.aimRangePctY;
        }
        if (rx > 0.0f || ry > 0.0f) {
            if (rx <= 0.0f) rx = ry;
            if (ry <= 0.0f) ry = rx;
            trackerRangePercent = std::clamp((rx + ry) * 0.5f, 1.0f, 100.0f);
        } else {
            // 首帧兜底：使用动态最大范围
            const float maxX = static_cast<float>(std::clamp(cfgLocal.dynamicRangeMaxXPercent, 10, 100));
            const float maxY = static_cast<float>(std::clamp(cfgLocal.dynamicRangeMaxYPercent, 10, 100));
            trackerRangePercent = (maxX + maxY) * 0.5f;
        }
    }

    if (cfgLocal.plbTrack.enabled) {
        if (m_plbTrackBackendApplied != cfgLocal.plbTrack.trackBackend) {
            m_plbTracker.reset();
            m_refMotTracker.reset();
            m_plbTrackBackendApplied = cfgLocal.plbTrack.trackBackend;
        }
        WhizTargetBox picked{};
        int outSlot = 0;
        float baseConf = 0.5f;
        if (trackConfTier == 0) baseConf = std::clamp(cfg.priorityMinConf, 0.0f, 1.0f);
        else if (trackConfTier == 1) baseConf = std::clamp(cfg.lagMinConf, 0.0f, 1.0f);
        else if (trackConfTier == 2) baseConf = std::clamp(cfg.otherMinConf, 0.0f, 1.0f);
        const bool useRefMot = (cfgLocal.plbTrack.trackBackend == 1);
        const bool pickedOk = useRefMot
            ? m_refMotTracker.pickTarget(boxes, indices, cx, cy,
                  static_cast<int>(std::lround(trackerRangePercent)),
                  static_cast<int>(frame.cols), static_cast<int>(frame.rows),
                  baseConf, cfgLocal.priorityClassId, cfgLocal.lagClassId, cfgLocal.otherClassId,
                  cfgLocal.plbTrack, picked, outSlot)
            : m_plbTracker.pickTarget(boxes, indices, cx, cy,
                  static_cast<int>(std::lround(trackerRangePercent)),
                  static_cast<int>(frame.cols), static_cast<int>(frame.rows),
                  baseConf, cfgLocal.priorityClassId, cfgLocal.lagClassId, cfgLocal.otherClassId,
                  cfgLocal.plbTrack, picked, outSlot);
        if (!pickedOk) {
            {
                std::lock_guard<std::mutex> lk(m_stateMutex);
                m_lastAimResult = {};
            }
            const bool physicalPl = monitorMouseLeft() != 0;
            const bool logicalFireDown = physicalPl || m_triggerLeftDown;
            finalizeTriggerMacro();
            {
                const bool recoilGate = cfg.manualModeEnabled ? (trigGate && cfg.manualRecoil && m_triggerLeftDown) : logicalFireDown;
                tryPushRecoilCompensation(cfgLocal, recoilGate, false, false);
            }
            {
                WhizConfig dzCfg = cfgLocal;
                if (cfg.manualModeEnabled && !(runFullAim && cfg.manualContinuousAim && crosshairFoundThisFrame)) {
                    dzCfg.deadzone.enabled = false;
                }
                updateDeadzoneFromFrame(dzCfg, cx, cy, nullptr, std::chrono::steady_clock::now());
            }
            return;
        }
        // 仅预测（目标丢失帧）时不驱动自瞄移动，避免“扯空气”。
        // outSlot < 0 表示本帧未匹配到真实 detection（tracker 在 maxMissFrames 内用预测框续命）。
        if (outSlot < 0) {
            {
                std::lock_guard<std::mutex> lk(m_stateMutex);
                m_lastAimResult = {};
            }
            const bool physicalPl = monitorMouseLeft() != 0;
            const bool logicalFireDown = physicalPl || m_triggerLeftDown;
            finalizeTriggerMacro();
            tryPushRecoilCompensation(cfgLocal, logicalFireDown, false, false);
            updateDeadzoneFromFrame(cfgLocal, cx, cy, nullptr, std::chrono::steady_clock::now());
            return;
        }
        boxesUse = {picked};
        indicesUse = {0};
    }

    if (triggerStandalone && !runFullAim) {
        const bool physicalPl = monitorMouseLeft() != 0;
        const bool logicalFireDown = physicalPl || m_triggerLeftDown;
        const float trigAimVert =
            boxesUse.empty() ? 0.5f : std::clamp(targetLocForClass(boxesUse.front().classId), 0.0f, 1.0f);
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_lastAimResult = {};
            m_overlayTier = overlayTierDisplay;
            m_overlayHeadFreezeActive = freezeActive;
            m_overlayHeadFreezeRemainMs = freezeRemainMs;
            if (!boxesUse.empty()) {
                m_overlayTriggerBoxValid = true;
                const auto& ob = boxesUse[0];
                m_overlayTriggerBox = ob;
                m_overlayTriggerAimX = ob.x + ob.w * 0.5f;
                m_overlayTriggerAimY = ob.y + ob.h * trigAimVert;
            }
            else {
                m_overlayTriggerBoxValid = false;
                m_overlayTriggerBox = {};
                m_overlayTriggerAimX = 0.0f;
                m_overlayTriggerAimY = 0.0f;
            }
        }
        m_macroLastBoxes = boxesUse;
        m_macroLastIndices = indicesUse;
        m_macroHasValidTargets = !boxesUse.empty();
        finalizeTriggerMacro();
        tryPushRecoilCompensation(cfgLocal, logicalFireDown, !boxesUse.empty(), false);
        updateDeadzoneFromFrame(cfgLocal, cx, cy, boxesUse.empty() ? nullptr : &boxesUse[0],
            std::chrono::steady_clock::now());
        return;
    }

    const float aimVertical = std::clamp(targetLocForClass(boxesUse.front().classId), 0.0f, 1.0f);
    float deltaMs = 16.67f;
    {
        const auto nowPl = std::chrono::steady_clock::now();
        if (m_hasAimPipelineDt) {
            deltaMs = std::chrono::duration<float, std::milli>(nowPl - m_lastAimPipelineTime).count();
            deltaMs = std::clamp(deltaMs, 4.0f, 120.0f);
        }
        m_lastAimPipelineTime = nowPl;
        m_hasAimPipelineDt = true;
    }
    m_macroLastBoxes = boxesUse;
    m_macroLastIndices = indicesUse;
    m_macroHasValidTargets = true;

    std::vector<WhizTargetBox> boxesForPipeline = boxesUse;
    std::vector<int> indicesForPipeline = indicesUse;

    const bool physicalPl = monitorMouseLeft() != 0;
    const bool logicalFireDown = physicalPl || m_triggerLeftDown;

    bool blockYAxis = false;
    if (cfgLocal.blockYWhileFiring && logicalFireDown) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_physLeftDownTime).count();
        blockYAxis = ms >= cfgLocal.blockYDelayMs;
    }
    // 痞老板：检测态压枪偏移并入 aimXf/aimYf，再进入 PID/算法链路。这里等价实现：把压枪偏移作为额外误差传入管线。
    float recoilAimOffsetX = 0.0f;
    float recoilAimOffsetY = 0.0f;
    // 保持“压枪目标判断”有效：需要处于允许压枪的锁定/范围门控内才注入偏移。
    bool allowRecoilTargetNow = true;
    if (cfgLocal.simpleRecoilOnlyWhenLocked) {
        const auto& b0 = boxesUse[0];
        const float targetX = b0.x + b0.w * 0.5f;
        const float targetY = b0.y + b0.h * aimVertical;
        float errX0 = targetX - cx;
        float errY0 = targetY - cy;
        if (!(crosshairFoundThisFrame && cfgLocal.crosshairFinder.enabled))
            errX0 += static_cast<float>(cfgLocal.aimXOffsetPx);
        if (blockYAxis) errY0 = 0.0f;
        const float pct = static_cast<float>(std::clamp(cfgLocal.aimRangePercent, 10, 100));
        const float halfRangeX = cx * pct / 100.0f;
        const float halfRangeY = cy * pct / 100.0f;
        allowRecoilTargetNow = (std::fabs(errX0) <= halfRangeX) && (std::fabs(errY0) <= halfRangeY);
    }
    if (cfgLocal.plbRecoil.enabled && trigGate && logicalFireDown && allowRecoilTargetNow) {
        const bool triggerRecoilActive = m_triggerLeftDown;
        if (cfgLocal.ballisticRecoilUseFile && !cfgLocal.plbRecoilWeaponFile.empty()) {
            // 推进弹道序列（不在检测态单独下发位移），并用当前偏移并入瞄准误差
            (void)whizPlbRecoilComputeShift(m_plbRecoilRt, cfgLocal.plbRecoil, trigGate, physicalPl, triggerRecoilActive, true);
            const auto pr = whizPlbRecoilAimOffsetForTriggerPx(m_plbRecoilRt, cfgLocal.plbRecoil);
            recoilAimOffsetX = pr.first;
            recoilAimOffsetY = pr.second;
        } else {
            // 推进简易压枪序列（累计Y）并入瞄准误差
            (void)whizSimpleRecoilComputeShift(m_simpleRecoilRt, cfgLocal, trigGate, physicalPl, triggerRecoilActive, allowRecoilTargetNow);
            recoilAimOffsetY = static_cast<float>(m_simpleRecoilRt.totalMovedY);
        }
    }
    WhizAimResult result = m_pipeline->process(boxesForPipeline, indicesForPipeline, cx, cy, cfgLocal, aimVertical, deltaMs,
        blockYAxis, cfgLocal.aimXOffsetPx, crosshairFoundThisFrame, recoilAimOffsetX, recoilAimOffsetY);

    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_lastAimResult = result;
        m_overlayTier = overlayTierDisplay;
        m_overlayHeadFreezeActive = freezeActive;
        m_overlayHeadFreezeRemainMs = freezeRemainMs;
        if (!boxesUse.empty()) {
            m_overlayTriggerBoxValid = true;
            const auto& ob = boxesUse[0];
            m_overlayTriggerBox = ob;
            m_overlayTriggerAimX = ob.x + ob.w * 0.5f;
            m_overlayTriggerAimY = ob.y + ob.h * aimVertical;
        } else {
            m_overlayTriggerBoxValid = false;
            m_overlayTriggerBox = {};
            m_overlayTriggerAimX = 0.0f;
            m_overlayTriggerAimY = 0.0f;
        }
    }
    const auto now = std::chrono::steady_clock::now();
    updateDeadzoneFromFrame(cfgLocal, cx, cy, boxesUse.empty() ? nullptr : &boxesUse[0], now);
    const bool deadzoneHit = m_deadzoneActive;

    if (result.shouldMove) {
        int outDx = result.moveX;
        int outDy = result.moveY;

        // 拟人轨迹：融合时间包络 + 双频 + 随机 + 短距离降级 + 自适应缩放。
        if (!deadzoneHit && cfgLocal.humanize.enabled) {
            if (!m_humanizeActive) {
                m_humanizeActive = true;
                m_humanizeStartAt = now;
            }
            const int dur = std::max(60, cfgLocal.humanize.durationMs);
            const float t = std::clamp(static_cast<float>(std::chrono::duration_cast<std::chrono::milliseconds>(now - m_humanizeStartAt).count()) / static_cast<float>(dur), 0.0f, 1.0f);
            const float env = std::sin(3.1415926f * t); // 0->峰值->0

            const float dist = std::sqrt(static_cast<float>(outDx * outDx + outDy * outDy));
            const int shortPx = std::max(0, cfgLocal.humanize.shortDistanceStraightPx);
            if (dist > static_cast<float>(shortPx)) {
                float scale = 1.0f;
                if (cfgLocal.humanize.adaptiveScale) {
                    scale = std::clamp((dist - static_cast<float>(shortPx)) / 28.0f, 0.0f, 1.0f);
                }
                const float baseX = static_cast<float>(cfgLocal.humanize.xOffset) * env * scale;
                const float baseY = static_cast<float>(cfgLocal.humanize.yOffset) * env * scale;
                const float w1 = std::sin((3.1415926f * 2.0f) * t);
                const float w2 = cfgLocal.humanize.dualFreq ? std::sin((3.1415926f * 5.0f) * t + 0.61f) : 0.0f;
                std::uniform_real_distribution<float> rnd(-cfgLocal.humanize.randomJitter, cfgLocal.humanize.randomJitter);
                const float jx = rnd(m_rng);
                const float jy = rnd(m_rng);

                outDx += static_cast<int>(std::lround(baseX + 0.45f * w1 + 0.25f * w2 + jx));
                outDy += static_cast<int>(std::lround(baseY + 0.35f * w1 + 0.20f * w2 + jy));
            }
        }

        if (outDx != 0 || outDy != 0) {
            pushMoveCmd({outDx, outDy, static_cast<unsigned long long>(GetTickCount64())});
        }
    }
    else {
        m_humanizeActive = false;
    }
    finalizeTriggerMacro();
    tryPushRecoilCompensation(cfgLocal, logicalFireDown, !boxesUse.empty(), true);

    // 已关闭 perf 日志输出（按需可再开启）。
}

void WhizKidPlugin::onFrame(const cv::Mat& frame,
    const std::vector<DetectionResult>& detections,
    IInferenceBackend* backend) {
    applyDeferredDisableIfNeeded();

    // 对齐 VTX：类别表在「模型变为已加载」时取一次，不在每帧调用 getLabels（避免分配/拷贝拖慢 onFrame）。
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        const bool nowLoaded = backend != nullptr && backend->isModelLoaded();
        if (!nowLoaded) {
            m_runtimeModelLoaded = false;
            m_runtimeModelName.clear();
            m_runtimeClassLabels.clear();
        } else {
            const bool wasLoaded = m_runtimeModelLoaded;
            m_runtimeModelLoaded = true;
            if (!wasLoaded) {
                m_runtimeClassLabels = backend->getLabels();
                m_runtimeModelName = backend->getModelVersionTag();
            }
        }
    }

    m_stats.frameCount.fetch_add(1, std::memory_order_relaxed);
    processDetections(frame, detections);
}

void WhizKidPlugin::onDrawOverlay(ImDrawList* drawList, const ImVec2& imgOrigin,
    float scaleX, float scaleY, const std::vector<DetectionResult>& detections) {
    WhizConfig cfg;
    WhizAimResult res;
    int fw = 0, fh = 0;
    float baseX = 0.0f, baseY = 0.0f;
    bool crosshairFound = false;
    bool triggerBoxValid = false;
    WhizTargetBox triggerBox{};
    bool trigIn = false;
    float trigErrX = 0.0f, trigErrY = 0.0f, trigHx = 0.0f, trigHy = 0.0f;
    int trigPhase = 0;
    {
        std::lock_guard<std::mutex> lk(m_cfgMutex);
        cfg = m_cfg;
    }
    WhizConfig cfgLocal = whizMergeAimButtonParams(cfg);
    WhizTriggerConfig trigVis{};
    float scanHalfWDet = 0.f;
    float scanHalfHUpDet = 0.f;
    float scanHalfHDownDet = 0.f;
    bool triggerGateForOverlay = false;
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        res = m_lastAimResult;
        fw = m_frameW;
        fh = m_frameH;
        baseX = m_lastAimBaseX;
        baseY = m_lastAimBaseY;
        crosshairFound = m_crosshairFound;
        triggerBoxValid = m_overlayTriggerBoxValid;
        triggerBox = m_overlayTriggerBox;
        trigIn = m_overlayTriggerInTrig;
        trigErrX = m_overlayTriggerErrX;
        trigErrY = m_overlayTriggerErrY;
        trigHx = m_overlayTriggerHx;
        trigHy = m_overlayTriggerHy;
        trigPhase = m_overlayTriggerPhase;
        scanHalfWDet = m_overlayCrosshairScanHalfWDet;
        scanHalfHUpDet = m_overlayCrosshairScanHalfHUpDet;
        scanHalfHDownDet = m_overlayCrosshairScanHalfHDownDet;
        trigVis = m_lastMergedTriggerForOverlay;
        triggerGateForOverlay = m_lastTriggerGateForOverlay;
    }
    if (fw <= 0 || fh <= 0) return;

    const float frameCenterX = static_cast<float>(fw) * 0.5f;
    const float frameCenterY = static_cast<float>(fh) * 0.5f;
    const float baseCx = (baseX > 0.0f) ? baseX : frameCenterX;
    const float baseCy = (baseY > 0.0f) ? baseY : frameCenterY;
    const float cx = imgOrigin.x + baseCx * scaleX;
    const float cy = imgOrigin.y + baseCy * scaleY;

    const auto anyGlobalAimDown = [&](const WhizConfig& c) {
        for (int k : {c.aimButton, c.aimButton2, c.aimButton3, c.aimButton4, c.aimButton5}) {
            if (k > 0 && whizIsButtonPressed(this, k, c.deviceType)) return true;
        }
        return false;
    };
    const bool aimKeyDown = anyGlobalAimDown(cfg);
    const bool adsDown = (monitorMouseRight() != 0);
    const bool showTargetOverlays = (aimKeyDown || adsDown || triggerGateForOverlay);

    if (cfg.showFov) {
        // 动态范围开启时，使用 pipeline 回传的实时范围；否则退回固定范围。
        const float pctX = (res.aimRangePctX > 0.0f)
            ? res.aimRangePctX
            : static_cast<float>(std::clamp(cfgLocal.aimRangePercent, 10, 100));
        const float pctY = (res.aimRangePctY > 0.0f)
            ? res.aimRangePctY
            : pctX;

        const float rx = (static_cast<float>(fw) * 0.5f) * pctX / 100.0f * scaleX;
        const float ry = (static_cast<float>(fh) * 0.5f) * pctY / 100.0f * scaleY;
        // 范围统一使用矩形表达：与推理框坐标系一致，固定/动态行为与可视化完全一致。
        drawList->AddRect(
            ImVec2(cx - rx, cy - ry),
            ImVec2(cx + rx, cy + ry),
            IM_COL32(120, 190, 255, 110),
            0.0f, 0, 1.0f);
    }
    if (cfg.crosshairFinder.enabled) {
        if (cfg.showCrosshairScanRange && scanHalfWDet > 0.5f) {
            const float halfW = scanHalfWDet * scaleX;
            const float halfHUp = scanHalfHUpDet * scaleY;
            const float halfHDown = scanHalfHDownDet * scaleY;
            drawList->AddRect(
                ImVec2(cx - halfW, cy - halfHUp),
                ImVec2(cx + halfW, cy + halfHDown),
                IM_COL32(255, 200, 80, 150),
                0.0f, 0, 1.2f);
        }
        if (cfg.showCrosshairHitMarker && crosshairFound) {
            const ImU32 hit = IM_COL32(0, 255, 100, 255);
            drawList->AddCircleFilled(ImVec2(cx, cy), 4.0f, hit, 16);
        }
    }

    if (showTargetOverlays && trigVis.enabled && trigVis.showRange && triggerBoxValid) {
        const float hxPx = std::max(2.0f, trigHx) * scaleX;
        const float hyPx = std::max(2.0f, trigHy) * scaleY;
        // 扳机“范围可视化”按痞老板的准星圆直观显示；判定仍以距离公式为准。
        const float radiusPx = 0.5f * (hxPx + hyPx);

        const ImU32 fill = IM_COL32(255, 60, 60, 65);
        const ImU32 edge = IM_COL32(255, 60, 60, 225);
        drawList->AddCircleFilled(ImVec2(cx, cy), radiusPx, fill, 32);
        drawList->AddCircle(ImVec2(cx, cy), radiusPx, edge, 32, 1.8f);

        if (cfg.macro.flashEnabled) {
            // 宏阈值显示按“全局最大检测框”计算，忽略类别，避免被小框干扰。
            WhizTargetBox displayBox = triggerBox;
            float bestArea = triggerBox.w * triggerBox.h;
            for (const auto& d : detections) {
                const float a = d.width * d.height;
                if (a > bestArea) {
                    bestArea = a;
                    displayBox = { d.x, d.y, d.width, d.height, d.classId, d.confidence };
                }
            }

            float bw = displayBox.w;
            float bh = displayBox.h;
            if (bw <= 1.0f && bh <= 1.0f) {
                bw *= static_cast<float>(fw);
                bh *= static_cast<float>(fh);
            }
            const bool heightOk = bh >= static_cast<float>(std::max(1, cfg.macro.flashHeightPx));
            const ImU32 mcol = heightOk ? IM_COL32(80, 255, 120, 210) : IM_COL32(255, 210, 80, 210);
            char th[128] = {};
            std::snprintf(th, sizeof(th), "H %.0f/%.0f",
                bh, static_cast<float>(std::max(1, cfg.macro.flashHeightPx)));
            const ImVec2 p = ImVec2(cx - radiusPx, cy - radiusPx - 16.0f);
            drawList->AddText(ImVec2(p.x + 1.0f, p.y + 1.0f), IM_COL32(0, 0, 0, 220), th);
            drawList->AddText(p, mcol, th);
        }
    }

    // 性能优化：移除高频调试文字绘制，仅保留宏阈值(H 当前/阈值)提示，降低右键按下时 overlay 开销。

    static bool s_overlayAimPointValid = false;
    static float s_overlayAimPointX = 0.0f;
    static float s_overlayAimPointY = 0.0f;
    static auto s_overlayAimPointAt = std::chrono::steady_clock::time_point{};

    if (showTargetOverlays && res.targetX > 0.0f && res.targetY > 0.0f) {
        s_overlayAimPointX = res.targetX;
        s_overlayAimPointY = res.targetY;
        s_overlayAimPointAt = std::chrono::steady_clock::now();
        s_overlayAimPointValid = true;
    }
    if (!showTargetOverlays) {
        s_overlayAimPointValid = false;
        return;
    }

    const auto nowOverlay = std::chrono::steady_clock::now();
    const bool holdValid = s_overlayAimPointValid &&
        (std::chrono::duration_cast<std::chrono::milliseconds>(nowOverlay - s_overlayAimPointAt).count() <= 90);
    if (!holdValid) return;

    const float tx = imgOrigin.x + s_overlayAimPointX * scaleX;
    const float ty = imgOrigin.y + s_overlayAimPointY * scaleY;
    ImU32 col = IM_COL32(0, 255, 80, 220);
    drawList->AddLine(ImVec2(cx, cy), ImVec2(tx, ty), col, 2.0f);
    drawList->AddLine(ImVec2(tx - 6.0f, ty), ImVec2(tx + 6.0f, ty), col, 2.0f);
    drawList->AddLine(ImVec2(tx, ty - 6.0f), ImVec2(tx, ty + 6.0f), col, 2.0f);
}

void WhizKidPlugin::runTriggerMacroLogic(const WhizConfig& cfg, bool aimDown, bool keyAllowsTrigger, float cx, float cy,
    int frameW, int frameH, bool crosshairFound) {
    if (!canRunCoreFeatures()) {
        if (m_triggerLeftDown) {
            deviceMouseButtonVk(VK_LBUTTON, false);
            noteTrigLmbReleasedForMerge();
            m_triggerLeftDown = false;
        }
        m_triggerRangeLatched = false;
        m_triggerPreDelayDone = false;
        m_triggerPreDelayMsEffective = 0;
        m_triggerToggleDownUp = true;
        m_triggerHasReleasedOnce = false;
        return;
    }
    try {
    const bool manualGateOk = !cfg.manualModeEnabled || !cfg.manualRequireCrosshairHit || crosshairFound;
    if (!aimDown || (cfg.manualModeEnabled && !manualGateOk)) {
        m_autoFlashWanted.store(false, std::memory_order_relaxed);
        if (m_triggerLeftDown) {
            deviceMouseButtonVk(VK_LBUTTON, false);
            noteTrigLmbReleasedForMerge();
            m_triggerLeftDown = false;
        }
        m_triggerRangeLatched = false;
        m_triggerPreDelayDone = false;
        m_triggerPreDelayMsEffective = 0;
        m_triggerToggleDownUp = true;
        m_triggerHasReleasedOnce = false;
        m_triggerLastTick = {};
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_overlayTriggerInTrig = false;
        m_overlayTriggerErrX = 0.0f;
        m_overlayTriggerErrY = 0.0f;
        m_overlayTriggerHx = 0.0f;
        m_overlayTriggerHy = 0.0f;
        m_overlayTriggerPhase = kTrigUiIdle;
        return;
    }

    const float screenArea = static_cast<float>(std::max(1, frameW * frameH));

    if (cfg.macro.adsEnabled && manualGateOk && m_macroHasValidTargets && !m_macroLastBoxes.empty()) {
        if (!m_macroAdsDown) {
            deviceMouseButtonVk(VK_RBUTTON, true);
            m_macroAdsDown = true;
        }
    } else if (m_macroAdsDown) {
        deviceMouseButtonVk(VK_RBUTTON, false);
        m_macroAdsDown = false;
    }

    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_overlayFlashAreaRatio = 0.0f;
        m_overlayFlashThreshold = std::max(0, cfg.macro.flashHeightPx);
        m_overlayFlashVk = std::clamp(cfg.macro.flashVk, 0, 255);
        m_overlayFlashClassOk = false;
        m_overlayFlashDown = m_autoFlashWanted.load(std::memory_order_relaxed);
    }

    if (cfg.macro.flashEnabled && manualGateOk && m_macroHasValidTargets && !m_macroLastBoxes.empty()) {
        const float thresholdH = static_cast<float>(std::max(1, cfg.macro.flashHeightPx));
        float maxCandidateHpx = 0.0f;
        bool classOk = !cfg.macro.flashFilterByClass;
        bool shouldFlash = false;

        for (const auto& b : m_macroLastBoxes) {
            bool curClassOk = true;
            if (cfg.macro.flashFilterByClass) {
                curClassOk = false;
                for (int cid : cfg.macro.flashClassIds) {
                    if (cid == b.classId) {
                        curClassOk = true;
                        break;
                    }
                }
            }
            if (!curClassOk) continue;
            classOk = true;

            float hpx = b.h;
            if (hpx <= 1.0f) hpx *= static_cast<float>(frameH);
            hpx = std::max(0.0f, hpx);
            maxCandidateHpx = std::max(maxCandidateHpx, hpx);
            if (hpx >= thresholdH) {
                shouldFlash = true;
                break;
            }
        }

        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayFlashAreaRatio = maxCandidateHpx;
            m_overlayFlashThreshold = std::max(0, cfg.macro.flashHeightPx);
            m_overlayFlashVk = std::clamp(cfg.macro.flashVk, 0, 255);
            m_overlayFlashClassOk = classOk;
            m_overlayFlashDown = m_autoFlashWanted.load(std::memory_order_relaxed);
        }
        m_autoFlashVk.store(std::clamp(cfg.macro.flashVk, 1, 255), std::memory_order_relaxed);
        m_autoFlashWanted.store(classOk && shouldFlash, std::memory_order_relaxed);
    } else {
        m_autoFlashWanted.store(false, std::memory_order_relaxed);
    }

    static auto s_lastBackflashAt = std::chrono::steady_clock::time_point{};
    if (cfg.macro.flashDodgeEnabled && cfg.macro.flashGrenadeClass >= 0 && m_macroHasValidTargets && !m_macroLastBoxes.empty()) {
        bool foundFlash = false;
        float bestConf = 0.0f;
        for (const auto& b : m_macroLastBoxes) {
            if (b.classId != cfg.macro.flashGrenadeClass) continue;
            foundFlash = true;
            bestConf = std::max(bestConf, b.score);
        }
        const auto now = std::chrono::steady_clock::now();
        const int waitMs = std::max(0, cfg.macro.flashDodgeWaitTime);
        const bool cooldownOk = (s_lastBackflashAt.time_since_epoch().count() == 0) ||
            (std::chrono::duration_cast<std::chrono::milliseconds>(now - s_lastBackflashAt).count() >= waitMs);
        if (foundFlash && bestConf >= std::clamp(cfg.macro.flashDodgeConf, 0.0f, 1.0f) && cooldownOk) {
            int px = std::clamp(cfg.macro.flashDodgeMovePixels, -1000, 1000);
            const int mode = std::clamp(cfg.macro.flashDodgeDirectionMode, 0, 2);
            if (mode == 1) px = -std::abs(px);
            else if (mode == 2) px = std::abs(px);
            else {
                float bestCx = static_cast<float>(frameW) * 0.5f;
                for (const auto& b : m_macroLastBoxes) {
                    if (b.classId == cfg.macro.flashGrenadeClass) { bestCx = b.x + b.w * 0.5f; break; }
                }
                px = (bestCx >= static_cast<float>(frameW) * 0.5f) ? -std::abs(px) : std::abs(px);
            }
            pushMoveCmd({px, 0, static_cast<unsigned long long>(GetTickCount64())});
            const int backDelay = std::max(0, cfg.macro.flashDodgeReturnDelayMs);
            if (backDelay > 0) {
                // 绝不在这里 detach 线程捕获 this：插件禁用/卸载时会 UAF 崩溃。
                // 用移动队列的 tsMs 做“到期时间”，由控制线程在到期后发送。
                pushMoveCmd({-px, 0, static_cast<unsigned long long>(GetTickCount64()) + static_cast<unsigned long long>(backDelay)});
            }
            s_lastBackflashAt = now;
        }
    }

    const WhizTriggerConfig& triggerCfg = cfg.trigger;
    constexpr int kTriggerFireVk = VK_LBUTTON;
    const bool triggerEnabled = triggerCfg.enabled;

    if (!triggerEnabled) {
        if (m_triggerLeftDown) {
            deviceMouseButtonVk(kTriggerFireVk, false);
            noteTrigLmbReleasedForMerge();
            m_triggerLeftDown = false;
        }
        m_triggerRangeLatched = false;
        m_triggerPreDelayDone = false;
        m_triggerPreDelayMsEffective = 0;
        m_triggerToggleDownUp = true;
        m_triggerHasReleasedOnce = false;
        m_triggerLastTick = {};
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayTriggerInTrig = false;
            m_overlayTriggerErrX = 0.0f;
            m_overlayTriggerErrY = 0.0f;
            m_overlayTriggerHx = 0.0f;
            m_overlayTriggerHy = 0.0f;
            m_overlayTriggerPhase = kTrigUiOff;
        }
        return;
    }

    WhizTargetBox trigBox{};
    bool hasTrigBox = false;
    float aimPtX = 0.0f;
    float aimPtY = 0.0f;
    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        hasTrigBox = m_overlayTriggerBoxValid;
        if (hasTrigBox) {
            trigBox = m_overlayTriggerBox;
            aimPtX = m_overlayTriggerAimX;
            aimPtY = m_overlayTriggerAimY;
        }
    }

    // 本帧 overlay：当前框+准星；扳机判定用上一帧 commit 的 LastDistance/TriggerWidth（与同系实现一致的 1 帧延迟）
    const float rangeOpenFire = static_cast<float>(triggerCfg.triggerScalePercent) / 100.0f;
    const float trigErrX = hasTrigBox ? (aimPtX - cx) : 0.0f;
    const float trigErrY = hasTrigBox ? (aimPtY - cy) : 0.0f;
    const float triggerOpenThresholdPx = (hasTrigBox && trigBox.w > 0.0f) ? (trigBox.w * rangeOpenFire) : 0.0f;
    const float radius = (hasTrigBox && triggerOpenThresholdPx > 0.0f) ? std::max(2.0f, triggerOpenThresholdPx) : 0.0f;

    const bool runTrigFsm = (m_trigAutoProcessedSeq != m_aimLogicFrameSeq);
    if (runTrigFsm)
        m_trigAutoProcessedSeq = m_aimLogicFrameSeq;

    // 当帧判定：与痞老板一致，使用当帧误差/框宽直接做开火门限判断，并把压枪偏移计入距离（影响是否在扳机范围内）。
    const bool targetExists = hasTrigBox && trigBox.w > 0.0f;
    float errX = trigErrX;
    float errY = trigErrY;
    const bool logicalFireDownNow = (monitorMouseLeft() != 0) || m_triggerLeftDown;
    if (cfg.blockYWhileFiring && logicalFireDownNow) {
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - m_physLeftDownTime).count();
        if (ms >= cfg.blockYDelayMs)
            errY = 0.0f;
    }
    // 痞老板在计算 LastDistance 前会把“检测态压枪偏移”加进 aimXf/aimYf；这里等价地把偏移叠加到误差上。
    if (cfg.ballisticRecoilUseFile && cfg.plbRecoil.enabled && !cfg.plbRecoilWeaponFile.empty()) {
        const auto pr = whizPlbRecoilAimOffsetForTriggerPx(m_plbRecoilRt, cfg.plbRecoil);
        errX += pr.first;
        errY += pr.second;
    } else if (cfg.plbRecoil.enabled) {
        errY += static_cast<float>(m_simpleRecoilRt.totalMovedY);
    }
    const float currentDistance = std::sqrt(errX * errX + errY * errY);
    const bool targetInRange = targetExists && (currentDistance <= triggerOpenThresholdPx);
    const bool inRangeNow = targetInRange;
    const bool keyPressed = keyAllowsTrigger;

    if (!runTrigFsm) {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_overlayTriggerErrX = trigErrX;
        m_overlayTriggerErrY = trigErrY;
        m_overlayTriggerHx = radius;
        m_overlayTriggerHy = radius;
        return;
    }

    auto resetTimingState = [&]() {
        m_triggerPreDelayDone = false;
        m_triggerToggleDownUp = true;
        m_triggerLastTick = std::chrono::steady_clock::now();
        int jitter = 0;
        if (triggerCfg.dynamicDelayEnabled) {
            const int mag = std::uniform_int_distribution<int>(1, 10)(m_rng);
            const int sign = std::uniform_int_distribution<int>(0, 1)(m_rng) ? 1 : -1;
            jitter = sign * mag;
        }
        m_triggerPreDelayMsEffective = std::max(0, triggerCfg.fireDelayMs + jitter);
    };

    auto releaseLeftOnce = [&]() {
        if (!m_triggerHasReleasedOnce) {
            deviceMouseButtonVk(kTriggerFireVk, false);
            m_triggerHasReleasedOnce = true;
        }
        if (m_triggerLeftDown) noteTrigLmbReleasedForMerge();
        m_triggerLeftDown = false;
    };

    int overlayPhase = kTrigUiIdle;
    const bool inTrigDisplay = m_triggerRangeLatched ? true : inRangeNow;

    if (!keyPressed) {
        releaseLeftOnce();
        m_triggerRangeLatched = false;
        resetTimingState();
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayTriggerInTrig = false;
            m_overlayTriggerErrX = trigErrX;
            m_overlayTriggerErrY = trigErrY;
            m_overlayTriggerHx = radius;
            m_overlayTriggerHy = radius;
            m_overlayTriggerPhase = kTrigUiIdle;
        }
        return;
    }

    m_triggerHasReleasedOnce = false;

    if (!m_triggerRangeLatched) {
        if (!targetInRange) {
            resetTimingState();
            {
                std::lock_guard<std::mutex> lk(m_stateMutex);
                m_overlayTriggerInTrig = inTrigDisplay;
                m_overlayTriggerErrX = trigErrX;
                m_overlayTriggerErrY = trigErrY;
                m_overlayTriggerHx = radius;
                m_overlayTriggerHy = radius;
                m_overlayTriggerPhase = kTrigUiWaitCircle;
            }
            return;
        }
        m_triggerRangeLatched = true;
        resetTimingState();
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayTriggerInTrig = inTrigDisplay;
            m_overlayTriggerErrX = trigErrX;
            m_overlayTriggerErrY = trigErrY;
            m_overlayTriggerHx = radius;
            m_overlayTriggerHy = radius;
            m_overlayTriggerPhase = kTrigUiPreheat;
        }
        return;
    }

    if (!targetExists) {
        if (triggerCfg.autoStopOnLost) {
            releaseLeftOnce();
            m_triggerRangeLatched = false;
            resetTimingState();
            {
                std::lock_guard<std::mutex> lk(m_stateMutex);
                m_overlayTriggerInTrig = false;
                m_overlayTriggerErrX = trigErrX;
                m_overlayTriggerErrY = trigErrY;
                m_overlayTriggerHx = radius;
                m_overlayTriggerHy = radius;
                m_overlayTriggerPhase = kTrigUiIdle;
            }
            return;
        }
    }

    const auto now = std::chrono::steady_clock::now();
    if (m_triggerLastTick.time_since_epoch().count() == 0)
        m_triggerLastTick = now;
    const int dt = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(now - m_triggerLastTick).count());

    const int intervalDelay = std::max(0, triggerCfg.fireIntervalMs);

    if (!m_triggerPreDelayDone) {
        if (dt >= m_triggerPreDelayMsEffective) {
            m_triggerPreDelayDone = true;
            m_triggerLastTick = now;
        }
        {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            m_overlayTriggerInTrig = inTrigDisplay;
            m_overlayTriggerErrX = trigErrX;
            m_overlayTriggerErrY = trigErrY;
            m_overlayTriggerHx = radius;
            m_overlayTriggerHy = radius;
            m_overlayTriggerPhase = kTrigUiPreheat;
        }
        return;
    }

    if (triggerCfg.holdMode) {
        if (!m_triggerLeftDown) {
            m_trigLmbPhysBeforeInject = whizIsButtonPressed(this, 1, cfg.deviceType);
            deviceMouseButtonVk(kTriggerFireVk, true);
            m_triggerLeftDown = true;
        }
        overlayPhase = kTrigUiFire;
    } else {
        const int dt2 = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(now - m_triggerLastTick).count());
        if (dt2 >= intervalDelay) {
            if (m_triggerToggleDownUp) {
                m_trigLmbPhysBeforeInject = whizIsButtonPressed(this, 1, cfg.deviceType);
                deviceMouseButtonVk(kTriggerFireVk, true);
                m_triggerLeftDown = true;
                m_triggerToggleDownUp = false;
            } else {
                deviceMouseButtonVk(kTriggerFireVk, false);
                if (m_triggerLeftDown) noteTrigLmbReleasedForMerge();
                m_triggerLeftDown = false;
                m_triggerToggleDownUp = true;
            }
            m_triggerLastTick = now;
            overlayPhase = m_triggerLeftDown ? kTrigUiFire : kTrigUiTapGap;
        } else if (!m_triggerToggleDownUp) {
            overlayPhase = kTrigUiFire;
        } else {
            overlayPhase = kTrigUiTapGap;
        }
    }

    {
        std::lock_guard<std::mutex> lk(m_stateMutex);
        m_overlayTriggerInTrig = inTrigDisplay;
        m_overlayTriggerErrX = trigErrX;
        m_overlayTriggerErrY = trigErrY;
        m_overlayTriggerHx = radius;
        m_overlayTriggerHy = radius;
        m_overlayTriggerPhase = overlayPhase;
    }
    } catch (...) {
        m_triggerRangeLatched = false;
        m_triggerPreDelayDone = false;
        m_triggerPreDelayMsEffective = 0;
        m_triggerToggleDownUp = true;
        m_triggerHasReleasedOnce = false;
        m_triggerLastTick = {};
        if (m_macroFlashDown) {
            const int vk = std::clamp(m_macroFlashVkDown, 1, 255);
            if (vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON || vk == VK_XBUTTON1 || vk == VK_XBUTTON2)
                deviceMouseButtonVk(vk, false);
            else
                deviceKeyboardVk(vk, false);
            m_macroFlashDown = false;
            m_macroFlashVkDown = 0;
        }
    }
}
