#pragma once

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <VortexPlugin.h>
#include <imgui.h>
#include <opencv2/core/mat.hpp>
#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>

#include "WhizKid.Types.h"
#include "WhizKid.Plankton.h"
#include "WhizKid.RefMotTracker.h"

class WhizAimPipeline;

class WhizKidPlugin final : public IPlugin {
public:
    const char* getName() const override { return "天才少年"; }
    const char* getVersion() const override { return "2.1.0"; }
    const char* getDescription() const override { return "Whiz Kid 配置与调试插件"; }
    const char* getAuthor() const override { return "Whiz Kid"; }

    bool init() override;
    void shutdown() override;
    void onEnable() override;
    void onDisable() override;

    void onFrame(const cv::Mat& frame,
        const std::vector<DetectionResult>& detections,
        IInferenceBackend* backend) override;

    void onDrawOverlay(ImDrawList* drawList,
        const ImVec2& imgOrigin,
        float scaleX, float scaleY,
        const std::vector<DetectionResult>& detections) override;

    void onDrawUI() override;
    void onRawFrame(const unsigned char* bgraData, int width, int height, int stride) override;

    // config
    void loadConfig();
    void saveConfig();
    void syncPlbRecoilFromWeaponFileIfExists();
    bool saveActivePlbRecoilWeaponFile();
    bool loadActivePlbRecoilWeaponFile();
    void importPlbRecoilFromJsonString(const std::string& s);
    std::string exportPlbRecoilToJsonString() const;
    void refreshConfigList();
    void saveConfigAs(const std::string& name);
    void loadConfigByName(const std::string& name);
    void deleteConfigByName(const std::string& name);

    // aim logic
    void processDetections(const cv::Mat& frame, const std::vector<DetectionResult>& detections);
    static WhizConfig defaultConfig();

    // device & threads
    bool initDevice();
    void closeDevice();
    bool deviceMove(int dx, int dy);
    bool deviceMoveByType(WhizDeviceType t, int dx, int dy);
    /// 设备页「测试移动」：MAKCU 直连发 km.move，不经自瞄队列、不依赖 canRunCoreFeatures。
    void testMoveDeviceImmediate(int dx, int dy);
    /// SendInput only: mouse button down/up (VK_LBUTTON / VK_RBUTTON / VK_MBUTTON / VK_XBUTTON1 / VK_XBUTTON2).
    bool deviceMouseButtonVk(int vk, bool down);
    bool deviceMouseButtonByType(WhizDeviceType t, int vk, bool down);
    /// SendInput only: keyboard key down/up (low 8 bits of VK).
    bool deviceKeyboardVk(int vk, bool down);
    bool deviceKeyboardByType(WhizDeviceType t, int vk, bool down);
    bool deviceHeartbeat();
    bool deviceHeartbeatByType(WhizDeviceType t);
    bool deviceWriteLine(const std::string& line);
    void applyAxisMask(bool maskX, bool maskY);
    bool serialOpen();
    void serialClose();
    int serialRead(unsigned char* buffer, int size, int timeoutMs);
    void startThreads();
    void stopThreads();
    void controlThreadMain();
    void heartbeatThreadMain();
    void serialRxThreadMain();
    void crosshairWorkerMain();
    void macroThreadMain();
    bool popMoveCmd(WhizMoveCmd& cmd);
    void pushMoveCmd(const WhizMoveCmd& cmd);
    bool deviceSupportsAxisMask(WhizDeviceType t) const;
    bool deviceSetAxisMask(WhizDeviceType t, bool maskX, bool maskY);
    int monitorMouseLeft() const;
    int monitorMouseRight() const;
    int monitorMouseMiddle() const;
    int monitorMouseSide1() const;
    int monitorMouseSide2() const;

    // ui
    void drawGeneralUI();
    void drawPidUI();
    void drawButtonParamsUI();
    void drawTargetUI();
    void drawCrosshairUI();
    void drawDeviceUI();
    void drawClassUI();
    void drawModelClassReferenceUI();
    void drawConfigUI();
    void drawStatsUI();
    void drawPlanktonUI();
    void drawRecoilUI();
    void drawTriggerUI();
    void drawMacroUI();
    void drawBackflashUI();
    void drawDeadzoneUI();
    void drawHumanizeUI();
    void drawMembershipUI();

private:
    void performDisableCleanup();
    void applyDeferredDisableIfNeeded();
    bool isLicenseAuthorized() const;
    bool canAccessCoreUi() const;
    bool canRunCoreFeatures() const;
    bool requireAuthorizedAction(const char* source, bool forceLockOnFail = false);
    bool activateLicense(const std::string& cardKey, std::string* reason = nullptr);
    bool validateLicenseCached(std::string* reason = nullptr);
    bool heartbeatLicense(std::string* reason = nullptr);
    bool licenseApiSelfCheck(std::string* report = nullptr);
    void forceLicenseLock(const char* reason);
    void markLicenseVerified(const std::string& token, const std::string& expireText);
    void updateLicenseHeartbeatStamp();
    bool isAnyAimDown(const WhizConfig& c) const;
    bool shouldRunCrosshair(const WhizConfig& cfg, bool aimDown) const;
    bool shouldRunAim(const WhizConfig& cfg, bool aimDown) const;
    bool shouldRunRecoil(const WhizConfig& cfg, bool recoilGate, bool hasAimTarget) const;
    void tryPushRecoilCompensation(const WhizConfig& cfg, bool recoilGate, bool hasAimTarget, bool aimWillHandleTarget);
    void updateDeadzoneFromFrame(const WhizConfig& cfgLocal, float cx, float cy, const WhizTargetBox* primaryBox,
        std::chrono::steady_clock::time_point now);
    void runTriggerMacroLogic(const WhizConfig& cfg, bool aimDown, bool keyAllowsTrigger, float cx, float cy, int frameW,
        int frameH, bool crosshairFound);
    /// 每帧一次：更新 1..6 键按下顺序（供扳机合并/辅助扳机键共用，避免两套 static 不同步导致小概率不触发）
    void updateTriggerPhysicalButtonPressOrder(const WhizConfig& c);
    int computeTriggerMergeKeyId(const WhizConfig& c, int activeAimKeyId);
    /// 自瞄键已激活时：另找「非当前自瞄键」且启用扳机的按下键，用于独立扳机参数/许可（如先按住中键再按自瞄）
    int computeAssistTriggerMergeKeyId(const WhizConfig& c, int activeAimKeyId);
    void noteTrigLmbReleasedForMerge();

    std::string m_pluginDir;
    std::string m_configDir;
    std::string m_configPath;
    std::string m_currentConfigName = "main";
    std::vector<std::string> m_configNames;

    mutable std::mutex m_cfgMutex;
    WhizConfig m_cfg;

    std::unique_ptr<WhizAimPipeline> m_pipeline;
    WhizPlbTracker m_plbTracker;
    WhizRefMotTracker m_refMotTracker;
    /// 与配置同步：切换跟踪方案时清空两套跟踪器，避免残留 ID/状态
    int m_plbTrackBackendApplied = -1;
    WhizPlbRecoilRuntime m_plbRecoilRt{};
    WhizSimpleRecoilRuntime m_simpleRecoilRt{};

    std::chrono::steady_clock::time_point m_physLeftDownTime{};
    bool m_physLeftWasDown = false;

    // 扳机状态：典型自动扳机状态机（前摇 / 范围锁 / 按住或速点 / 单次 left up）
    bool m_triggerLeftDown = false;
    /// 本次自动压左键前，左键是否已在按（独立纯扳机合并键用）
    bool m_trigLmbPhysBeforeInject = false;
    /// 纯自动左键松开后直到左键状态归零，不把左键当独立纯扳机合并候选
    bool m_trigSuppressLmbPureMergeUntilClear = false;
    bool m_triggerRangeLatched = false;
    bool m_triggerPreDelayDone = false;
    int m_triggerPreDelayMsEffective = 0;
    std::chrono::steady_clock::time_point m_triggerLastTick{};
    bool m_triggerToggleDownUp = true;
    bool m_triggerHasReleasedOnce = false;
    bool m_macroFlashUsedThisAimPress = false;
    bool m_macroFlashDown = false;
    int m_macroFlashVkDown = 0;
    std::chrono::steady_clock::time_point m_macroFlashDownTime{};
    std::atomic<bool> m_autoFlashWanted{false};
    std::atomic<int> m_autoFlashVk{0};
    bool m_macroAdsDown = false;
    bool m_prevPhysLeft = false;
    /// 物理左键或自动扳机注入左键按下（用于开火计时与 blockY）
    bool m_prevLogicalFireDown = false;
    std::vector<WhizTargetBox> m_macroLastBoxes;
    std::vector<int> m_macroLastIndices;
    bool m_macroHasValidTargets = false;
    /// 扳机逻辑每帧最多执行一轮
    uint64_t m_aimLogicFrameSeq = 0;
    uint64_t m_trigAutoProcessedSeq = 0;
    bool m_trigPhysPrevDown[7]{};
    std::deque<int> m_trigPhysPressOrder;
    mutable std::mutex m_stateMutex;
    WhizAimResult m_lastAimResult{};
    int m_frameW = 0;
    int m_frameH = 0;
    float m_lastAimBaseX = 0.0f;
    float m_lastAimBaseY = 0.0f;
    bool m_crosshairFound = false;
    bool m_overlayTriggerBoxValid = false;
    WhizTargetBox m_overlayTriggerBox{};
    float m_overlayTriggerAimX = 0.0f;
    float m_overlayTriggerAimY = 0.0f;
    bool m_overlayTriggerInTrig = false;
    float m_overlayTriggerErrX = 0.0f;
    float m_overlayTriggerErrY = 0.0f;
    float m_overlayTriggerHx = 0.0f;
    float m_overlayTriggerHy = 0.0f;
    // 迷你状态「扳机」行：m_overlayTriggerPhase 取值（与 Aim 里写入一致）
    static constexpr int kTrigUiOff = 0;           // 扳机关闭
    static constexpr int kTrigUiIdle = 1;          // 开但未按自瞄键、或收枪后待机
    static constexpr int kTrigUiWaitCircle = 2;   // 等进扳机圈
    static constexpr int kTrigUiPreheat = 3;      // 已锁圈，开火前摇
    static constexpr int kTrigUiFire = 4;         // 正在开火（按住 / 速点按下）
    static constexpr int kTrigUiTapGap = 5;       // 速点间隔（等 fireIntervalMs）
    static const char* trigUiPhaseLabel(int phase) noexcept {
        switch (phase) {
        case kTrigUiOff: return "关";
        case kTrigUiIdle: return "待机";
        case kTrigUiWaitCircle: return "等圈";
        case kTrigUiPreheat: return "前摇";
        case kTrigUiFire: return "开火";
        case kTrigUiTapGap: return "速点间隔";
        default: return "?";
        }
    }
    int m_overlayTriggerPhase = 0;
    /// 与 processDetections 内 cfgLocal.trigger 一致（含独立扳机合并），供 overlay 与 UI 可视化
    WhizTriggerConfig m_lastMergedTriggerForOverlay{};
    /// 自瞄键或「仅扳机」独立键按下时为 true，用于 overlay 扳机圈等
    bool m_lastTriggerGateForOverlay = false;
    bool m_runtimeModelLoaded = false;
    /// 宿主 getModelVersionTag()，可为空
    std::string m_runtimeModelName;
    /// 宿主 getLabels()，与检测 classId 下标一致
    std::vector<std::string> m_runtimeClassLabels;
    std::string m_classSyncLastModelName;
    std::vector<std::string> m_classSyncLastLabels;

    std::vector<unsigned char> m_latestFrameBGRA;
    int m_rawW = 0;
    int m_rawH = 0;
    int m_rawStride = 0;
    mutable std::mutex m_rawMutex;

    struct WhizCrosshairTask {
        std::vector<unsigned char> bgra;
        int w = 0;
        int h = 0;
        int stride = 0;
        int frameW = 0;
        int frameH = 0;
        WhizCrosshairFinderConfig cfg;
    };
    std::deque<WhizCrosshairTask> m_crosshairQueue;
    std::mutex m_crosshairMutex;
    std::condition_variable m_crosshairCv;
    bool m_crosshairWorkerFound = false;
    float m_crosshairWorkerX = 0.0f;
    float m_crosshairWorkerY = 0.0f;
    std::chrono::steady_clock::time_point m_crosshairWorkerAt{};

    std::deque<WhizMoveCmd> m_moveQueue;
    mutable std::mutex m_moveMutex;
    std::condition_variable m_moveCv;
    size_t m_moveQueueMax = 256;

    std::atomic<bool> m_enabled{false};
    std::atomic<bool> m_threadsRunning{false};
    std::thread m_controlThread;
    std::thread m_heartbeatThread;
    std::thread m_serialRxThread;
    std::thread m_crosshairWorkerThread;
    std::thread m_macroThread;

    HANDLE m_serialHandle = INVALID_HANDLE_VALUE;
    std::atomic<unsigned char> m_buttonMask{0};
    std::string m_serialBuffer;
    SOCKET m_udpSocket = INVALID_SOCKET;
    sockaddr_in m_udpAddr{};
    SOCKET m_monitorSocket = INVALID_SOCKET;
    bool m_wsaInited = false;
    unsigned int m_netMac = 0;
    unsigned int m_netIndexPts = 0;

    bool m_isConnected = false;
    bool m_isListening = false;
    std::string m_connectionStatus = "未连接";
    bool m_aimKeyWasDown = false;
    bool m_hasAimPressTime = false;
    std::chrono::steady_clock::time_point m_aimPressTime{};
    int m_currentAimDelayMs = 0;
    bool m_delKeyWasDown = false;
    bool m_disablePending = false;
    std::chrono::steady_clock::time_point m_disablePendingAt{};
    std::mt19937 m_rng{123456u};
    std::atomic<int> m_leftState{0};
    std::atomic<int> m_rightState{0};
    std::atomic<int> m_middleState{0};
    std::atomic<int> m_side1State{0};
    std::atomic<int> m_side2State{0};
    /// MAKCU：close 前置位；serialRx 对 MAKCU 不轮询键位（键位由 WhizKid.VtxMakcu 监听）；与 Vtx 串口互斥配合降低关端口竞态
    std::atomic<bool> m_makcuHaltSerialPoll{false};

    WhizRuntimeStats m_stats;
    bool m_showStandaloneWindow = true;
    bool m_disclaimerAccepted = false;
    bool m_disclaimerDeclined = false;

    // 会员授权状态（本地门禁框架；服务端接入前可用）
    bool m_licenseVerified = false;
    bool m_licenseBlocked = false;
    bool m_licenseUiLocked = true;
    std::string m_licenseKeyInput;
    std::string m_licenseToken;
    std::string m_licenseStatusText = "未验证";
    std::string m_licenseExpireText = "-";
    std::string m_licensePlanTypeLabel = "-";
    std::string m_licenseLastHeartbeatText = "-";
    std::chrono::steady_clock::time_point m_licenseLastHeartbeatAt{};
    std::chrono::steady_clock::time_point m_licenseLastValidateAt{};
    std::string m_licenseApiBaseUrl;
    bool m_licenseApiOnlineMode = true;
    bool m_licenseRememberLocal = false;
    std::string m_licenseApiLastReport;
    std::mutex m_licenseMutex;
    int m_licenseHeartbeatFailCount = 0;
    std::chrono::steady_clock::time_point m_licenseLastActivateAttemptAt{};
    std::chrono::steady_clock::time_point m_licenseLastValidateAttemptAt{};
    std::chrono::steady_clock::time_point m_licenseLastHeartbeatAttemptAt{};

    bool m_focusStandaloneWindow = true;
    bool m_uiMinimized = false;
    float m_windowIntroAlpha = 0.0f;
    float m_windowIntroOffsetY = 12.0f;
    bool m_windowIntroPlaying = true;
    bool m_windowOutroPlaying = false;
    float m_windowOutroT = 0.0f;
    bool m_barIntroPlaying = false;
    float m_barIntroT = 1.0f;
    int m_selectedClassIndex = 0;
    /// 按键独立参数页当前“参数按键”选择（1..6），供 mini 状态栏显示一致来源。
    int m_buttonParamsSelectedKey = 1;
    bool m_hasPickedColor = false;
    unsigned char m_pickedR = 0;
    unsigned char m_pickedG = 0;
    unsigned char m_pickedB = 0;
    float m_pickedH = 0;
    float m_pickedS = 0;
    float m_pickedV = 0;

    float m_overlayCrosshairScanHalfWDet = 0.0f;
    float m_overlayCrosshairScanHalfHUpDet = 0.0f;
    float m_overlayCrosshairScanHalfHDownDet = 0.0f;
    int m_overlayTier = 0;
    bool m_overlayHeadFreezeActive = false;
    int m_overlayHeadFreezeRemainMs = 0;
    float m_overlayFlashAreaRatio = 0.0f;
    int m_overlayFlashThreshold = 0;
    int m_overlayFlashVk = 0;
    bool m_overlayFlashClassOk = false;
    bool m_overlayFlashDown = false;

    bool m_hasLastPriorityPoint = false;
    float m_lastPriorityPointX = 0.0f;
    float m_lastPriorityPointY = 0.0f;
    std::chrono::steady_clock::time_point m_lastPrioritySeenAt{};
    bool m_hasLastLagCenter = false;
    float m_lastLagCenterX = 0.0f;
    float m_lastLagCenterY = 0.0f;
    /// 头部瞄准点相对「距头最近的滞后类框中心」的偏移（同屏时刷新）；冻结时随该滞后框中心平移（多目标时避免跟错身）
    bool m_hasHeadLagOffset = false;
    float m_headLagOffsetX = 0.0f;
    float m_headLagOffsetY = 0.0f;

    std::chrono::steady_clock::time_point m_lastAimPipelineTime{};
    bool m_hasAimPipelineDt = false;

    // 轻量性能诊断（定位长按自瞄卡顿来源）
    std::chrono::steady_clock::time_point m_perfLogWindowStart{};
    int m_perfFrames = 0;
    int m_perfReuseHits = 0;
    long long m_perfAimTotalUs = 0;
    unsigned long long m_perfLastSentOk = 0;
    unsigned long long m_perfLastSendFail = 0;
    std::atomic<unsigned long long> m_sendOkCount{0};
    std::atomic<unsigned long long> m_sendFailCount{0};
    long long m_perfOnFrameTotalUs = 0;
    int m_perfOnFrameSamples = 0;
    long long m_perfOnRawTotalUs = 0;
    int m_perfOnRawSamples = 0;
    long long m_perfDeviceMoveTotalUs = 0;
    int m_perfDeviceMoveSamples = 0;
    int m_perfDeviceMoveSlowCount = 0;
    int m_perfQueuePeak = 0;
    long long m_perfClassSubmitTotalUs = 0;
    int m_perfClassSubmitSamples = 0;
    long long m_perfCaptureSubmitTotalUs = 0;
    int m_perfCaptureSubmitSamples = 0;

    bool m_deadzoneActive = false;
    /// 时间模式：自瞄键按下且已过瞄准延迟后的计时会话（与是否有检测框无关）。
    bool m_deadzoneTimeArmed = false;
    std::chrono::steady_clock::time_point m_deadzoneTimeStartAt{};
    /// 已下发到设备的物理鼠标 X/Y 轴屏蔽状态（死区命中时屏蔽手抖，km.move 等注入仍有效）。
    bool m_axisMaskHwX = false;
    bool m_axisMaskHwY = false;
    bool m_humanizeActive = false;
    std::chrono::steady_clock::time_point m_humanizeStartAt{};

};

extern ImGuiContext* g_whizImguiContext;
void WhizLog(const char* text);
