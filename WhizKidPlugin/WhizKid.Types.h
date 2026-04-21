#pragma once

#include <chrono>
#include <string>
#include <vector>
#include <atomic>
#include <unordered_map>

enum class WhizDeviceType {
    SendInput = 0,
    MAKCU = 1,
    Net = 2,
    DhzBox = 3
};

/// 复杂模式：单轴 PID 动态参数
struct WhizComplexPidAxisConfig {
    float kpMin = 0.25f;
    float kpMax = 0.85f;
    float ki = 0.02f;
    float kd = 0.10f;
    float iMax = 25.0f;
    float curveP = 1.5f;
    int dynamicTimeMs = 220;
    bool timeDynamic = false;
};

/// 复杂模式：X/Y 可独立参数
struct WhizComplexPidConfig {
    WhizComplexPidAxisConfig axisX;
    WhizComplexPidAxisConfig axisY;
};

/// 压枪：单套时间序列 recoilX / recoilY / recoilMs
struct WhizPlbRecoilConfig {
    bool enabled = false;
    std::vector<int> recoilX;
    std::vector<int> recoilY;
    std::vector<int> recoilMs;
};

/// 多目标跟踪（简化：预测框 IoU/距离关联 + 锁定 ID，参数含义对齐 yolo.cpp track_*）
/// trackBackend：0=默认追踪（内置），1=新追踪（接入的 KalmanP 路径；互斥）
struct WhizPlbTrackConfig {
    bool enabled = false;
    /// 0 = 默认追踪，1 = 新追踪
    int trackBackend = 0;
    int targetSwitchCooldownMs = 100;
    int targetSwitchLeadPercent = 0;
    bool preferNearestCrosshair = false;
    int maxMissFrames = 8;
    int keepLockedMiss = 12;
    float minIou = 0.1f;
    float maxNormDist = 0.35f;
    float scoreBlend = 0.7f;
    float minScoreFactor = 0.5f;
    // 以下仅 trackBackend==1（新追踪）时使用，对应参考 Tracker_Init
    int refGenerate = 2;
    int refTerminate = 5;
    float refVxNoise = 1.0f;
    float refVyNoise = 1.0f;
    float refWNoise = 0.01f;
    float refHNoise = 0.01f;
    float refRStd = 5.0f;
};

/// 压枪运行时状态（每插件实例，避免静态变量串状态）
struct WhizPlbRecoilRuntime {
    int recoilIndex = 0;
    std::chrono::steady_clock::time_point recoilLastTime{};
    bool lastPhysicalLeftKeyPressed = false;
    bool lastTriggerRecoilActive = false;
    bool lastAimKeyDown = false;
};

/// 简易压枪（总长度 / 延迟 / 步进）运行时
struct WhizSimpleRecoilRuntime {
    int totalMovedY = 0;
    std::chrono::steady_clock::time_point burstStart{};
    std::chrono::steady_clock::time_point lastStepTime{};
    bool burstActive = false;
    bool lastPhysicalLeftKeyPressed = false;
    bool lastTriggerRecoilActive = false;
    bool lastAimKeyDown = false;
};

struct WhizTriggerConfig {
    bool enabled = false;
    bool showRange = true;
    int fireDelayMs = 100;
    int fireIntervalMs = 150;
    // 扳机开火区：准星到瞄准点距离 ≤ 框宽 × (triggerScalePercent/100)，与同系工程中 range_openFire 语义一致
    int triggerScalePercent = 100;
    bool dynamicDelayEnabled = false;
    bool holdMode = true;
    bool autoStopOnLost = true;
};

struct WhizDynamicThresholdPidConfig {
    bool autoParams = true;
    bool xyIndependent = false;

    float kp = 0.30f;
    float ki = 0.10f;
    float kd = 0.10f;
    float smooth = 1.00f;
    float speedScale = 1.00f;
    float hitThreshold = 4.00f;
    float minFactor = 1.60f;
    float maxFactor = 2.70f;
    float transitionSharpness = 5.00f;
    float transitionMidpoint = 0.00f;
    float minStableFrames = 2.00f;
    float errorTolerance = 3.00f;

    float xKp = 0.30f;
    float xKi = 0.10f;
    float xKd = 0.10f;
    float xSpeedScale = 1.00f;
    float xHitThreshold = 4.00f;
    float xMinFactor = 1.60f;
    float xMaxFactor = 2.70f;
    float xTransitionSharpness = 5.00f;
    float xTransitionMidpoint = 0.00f;
    float xMinStableFrames = 2.00f;
    float xErrorTolerance = 3.00f;

    float yKp = 0.30f;
    float yKi = 0.10f;
    float yKd = 0.10f;
    float ySpeedScale = 1.00f;
    float yHitThreshold = 4.00f;
    float yMinFactor = 1.60f;
    float yMaxFactor = 2.70f;
    float yTransitionSharpness = 5.00f;
    float yTransitionMidpoint = 0.00f;
    float yMinStableFrames = 2.00f;
    float yErrorTolerance = 3.00f;
};

struct WhizDiffPredictPidConfig {
    bool autoParams = true;
    float kp = 0.45f;
    float ki = 0.02f;
    float kd = 0.04f;
    float predWeightX = 0.50f;
    float predWeightY = 0.10f;
    float initScale = 0.60f;
    float rampTime = 0.50f;
    float outputMax = 150.00f;
    float iMax = 100.00f;
    float dMax = 50.00f;
    float alphaVel = 0.25f;
    float alphaAcc = 0.15f;
    float maxVel = 3000.00f;
    float maxAcc = 5000.00f;
};

/// Axiom 控制器：PID 参数（X/Y 独立 + 积分限幅 + 动态 P + Y 轴归零）
struct WhizAxiomPidConfig {
    bool enabled = false; // 新功能默认关闭：不影响现有算法

    float kpX = 0.26f;
    float kiX = 0.00f;
    float kdX = 0.00f;

    float kpY = 0.26f;
    float kiY = 0.00f;
    float kdY = 0.00f;

    // 积分抗饱和：对积分累积项的上限（按轴可独立）
    float integralClampX = 1000.0f;
    float integralClampY = 1000.0f;

    // 动态 P：Axiom 风格的非线性 Kp 调整（可选）
    bool dynamicKpEnabled = false;
    float dynamicKpStrength = 0.50f; // 0~1，越大动态增益越明显

    // Y 轴速度归零：抑制 Y 轴长期残留（可选）
    bool yAxisZeroEnabled = false;
    float yAxisZeroDelaySec = 0.60f;
};

/// 积分分离 PID（双轴各一 `WhizOpenSourcePidAxisController`）：比例/积分/微分 + 积分门控等。
/// 各限幅、死区、门控的默认与常见实现中常用初值同量级；Kp/Ki/Kd 无普适默认，需按实际误差标定。
/// 若误差为像素级且幅值大，默认死区 0.3、积分项死区 1.0 可能过窄，请按场景调大。
struct WhizOpenSourcePidConfig {
    float kpX = 0.1f;
    float kiX = 0.01f;
    float kdX = 0.05f;
    float kpY = 0.1f;
    float kiY = 0.01f;
    float kdY = 0.05f;
    float outputLimit = 10.0f;
    float integralLimit = 100.0f;
    float deadZone = 0.3f;
    float integralDeadzone = 1.0f;
    float integralGainThreshold = 50.0f;
    float integralGainRate = 0.015f;
};

struct WhizMouseDeadzoneConfig {
    bool enabled = false;
    int mode = 0; // 0=范围模式 1=时间模式
    /// 范围模式：与检测框同心，内矩形宽高=原框×rangePercent/100（50≈各边缩半）
    int rangePercent = 60;
    int timeDelayMs = 220; // 时间模式延迟
};

struct WhizHumanizeConfig {
    bool enabled = false;
    int xOffset = 5;      // -30~30
    int yOffset = 3;      // -30~30
    int durationMs = 220; // 0->峰值->0 时间包络
    bool dualFreq = true;
    float randomJitter = 0.25f;
    int shortDistanceStraightPx = 3;
    bool adaptiveScale = true;
};

struct WhizMacroConfig {
    bool flashEnabled = false;
    int flashHeightPx = 80;
    int flashVk = 0x46;
    bool flashFilterByClass = false;
    /// 爆闪目标类别（启用过滤时有效，最多 8 个）
    std::vector<int> flashClassIds;
    bool stopEnabled = false;
    bool adsEnabled = false;

    // 自动背闪
    bool flashDodgeEnabled = false;
    int flashGrenadeClass = 0;
    int flashDodgeMovePixels = 100;
    int flashDodgeWaitTime = 500;
    float flashDodgeConf = 0.5f;
    int flashDodgeDirectionMode = 0; // 0自动 1固定左 2固定右
    int flashDodgeReturnDelayMs = 120;
};

struct WhizRecoilParams {
    WhizPlbRecoilConfig plbRecoil;
    bool ballisticRecoilUseFile = true;
    std::string plbRecoilWeaponFile = "default.json";
    int simpleRecoilTotalPx = 2000;
    int simpleRecoilStartDelayMs = 15;
    int simpleRecoilStepPx = 1;
    bool simpleRecoilOnlyWhenLocked = false;
    bool blockYWhileFiring = false;
    int blockYDelayMs = 0;
    int aimXOffsetPx = 0;
};

struct WhizClassConfig {
    int classId = 0;
    std::string className;
    bool enabled = true;
    int priority = 0;
    bool enableForButton1 = true;
    bool enableForButton2 = true;
    bool enableForButton3 = true;
    bool enableForButton4 = true;
    bool enableForButton5 = true;
};

// 兼容旧配置字段（算法已移除，不再参与计算）
struct WhizPlbPidCoeff {
    float pX = 0.3f;
    float iX = 0.1f;
    float dX = 0.1f;
    float pY = 0.3f;
    float iY = 0.1f;
    float dY = 0.1f;
    float kf = 0.0f;
    int maxPixels = 15;
};

// 兼容旧配置字段（算法已移除，不再参与计算）
struct WhizUltimateAxisConfig {
    float kpStatic = 0.35f;
    float kiStatic = 0.025f;
    float kdStatic = 0.12f;
    float smoothStatic = 0.7f;
    float predWeightStatic = 0.15f;
    float kpDynamic = 0.85f;
    float kiDynamic = 0.005f;
    float kdDynamic = 0.15f;
    float smoothDynamic = 0.85f;
    float predWeightDynamic = 0.55f;
    float switchThreshold = 8.0f;
    float switchHysteresis = 3.0f;
    int consecutiveFrames = 3;
    float iMax = 25.0f;
    float iDeadzone = 2.5f;
    float iDecay = 0.97f;
    float leadCoeff = 0.04f;
    float leadMax = 40.0f;
    float leadDeadzone = 0.5f;
    float leadDecay = 0.8f;
    float initScale = 0.25f;
    float rampTime = 0.25f;
    float outputMaxStatic = 120.0f;
    float outputMaxDynamic = 180.0f;
};

struct WhizUltimatePidConfig {
    bool splitAxis = false;
    WhizUltimateAxisConfig axisX;
    WhizUltimateAxisConfig axisY;
};

struct WhizKalmanConfig {
    bool enabled = false;
    float processNoise = 1.0f;
    float measureNoise = 15.0f;
    float initialCovariance = 10.0f;
    float maxDtMs = 120.0f;
};

struct WhizDelayCompConfig {
    bool enabled = false;
    int extraLatencyMs = 0;
    float queueLatencyWeight = 1.0f;
    float deviceLatencyWeight = 1.0f;
    int maxCompensateMs = 120;
};

struct WhizPipelineConfig {
    bool enabled = false;
    int stage2SleepMs = 0;
    int stage3SleepMs = 0;
};

struct WhizLockPidAxisConfig {
    float kp = 0.035f;
    float ki = 0.002f;
    float kd = 0.700f;
    float predict = 0.200f;
    // rate=平滑(0~1)：1=不平滑，越低越平滑
    float rate = 1.0f;
};

struct WhizLockPidBaseConfig {
    // 兼容对方面板语义：越大越“放开”，推荐 9900；0 表示不限制（整体Limit 默认推荐 0）
    int kpLimit = 9900;
    int kiLimit = 9900;
    int kdLimit = 9900;
    int limit = 0;
    // ki_rate：预测响应系数（越低越慢越稳），推荐 0.05
    float kiRate = 0.05f;
    // ki_deadband：积分+预测死区（死区内积分+预测输出为 0）
    float kiDeadband = 0.0f;
};

struct WhizLockPidConfig {
    bool syncXY = false;
    WhizLockPidAxisConfig axisX;
    WhizLockPidAxisConfig axisY;
    WhizLockPidBaseConfig baseX;
    WhizLockPidBaseConfig baseY;
};

struct WhizButtonAimParams {
    bool pidEnabled = true;
    /// 0=Whiz内置，1=复杂模式，2=动态阈值，3=微分预测，4=锁死PID，5=Axiom（UI：自适应控制器），6=积分分离PID
    int pidAlgorithm = 0;
    float pX = 0.3f;
    float iX = 0.1f;
    float dX = 0.1f;
    float pY = 0.3f;
    float iY = 0.1f;
    float dY = 0.1f;
    float adaptiveStrength = 0.5f;
    float velocityGain = 0.3f;
    WhizDynamicThresholdPidConfig dynamicThresholdPid;
    WhizDiffPredictPidConfig diffPredictPid;
    WhizLockPidConfig lockPid;
    WhizAxiomPidConfig axiomPid;
    WhizOpenSourcePidConfig openSourcePid;
    int maxPixels = 15;
    int aimRangePercent = 50;
    bool dynamicRangeEnabled = false;
    int dynamicRangeMaxXPercent = 50;
    int dynamicRangeMaxYPercent = 50;
    int dynamicRangeMinXPercent = 20;
    int dynamicRangeMinYPercent = 20;
    int dynamicRangeRecoverDelayMs = 200;
    int targetStickiness = 30;
    int targetSwitchCooldownMs = 100;
    int targetSwitchLeadPercent = 0;
    bool preferNearestCrosshair = false;
    int maxMissFrames = 8;
    int keepLockedMiss = 12;
    float minIou = 0.1f;
    float maxNormDist = 0.35f;
    int trackBackend = 0;
    int refGenerate = 2;
    int refTerminate = 5;
    float refVxNoise = 1.0f;
    float refVyNoise = 1.0f;
    float refWNoise = 0.01f;
    float refHNoise = 0.01f;
    float refRStd = 5.0f;
    bool lockOnEnabled = false;
    int lockOnDistance = 10;
    float lockOnMultiplier = 3.0f;
    bool debounceEnabled = false;
    int debounceSize = 3;
    bool subPixelEnabled = true;
    bool trackEnabled = false;
    WhizComplexPidConfig complexPid;
    WhizKalmanConfig kalman;
    WhizDelayCompConfig delayComp;
    WhizPipelineConfig pipeline;
    WhizMouseDeadzoneConfig deadzone;
    WhizHumanizeConfig humanize;
};

struct WhizCrosshairFinderConfig {
    bool enabled = false;
    // 兼容旧配置：仍保留圆半径字段作为兜底，不在 UI 直接展示。
    int scanRadius = 30;
    // 新版矩形扫描范围（以屏幕中心为基准）：X 半宽、Y 向上、Y 向下。
    int scanRangeX = 30;
    int scanRangeYUp = 30;
    int scanRangeYDown = 30;
    int pickToleranceH = 10;
    int pickToleranceS = 30;
    int pickToleranceV = 30;
    // 找色命中后是否把命中点作为瞄准基点；关闭则仅用于门控/状态显示。
    bool useAsAimCenter = true;
    // 找色平滑系数（0~1）：越大越跟手，越小越平滑。
    float smoothFactor = 0.35f;
    int minMatchPixels = 3;
    bool scopeCheckEnabled = false;
    struct Segment {
        std::string name = "色段";
        bool enabled = true;
        float hMin = 0.0f;
        float hMax = 360.0f;
        float sMin = 0.0f;
        float sMax = 255.0f;
        float vMin = 0.0f;
        float vMax = 255.0f;
    };
    std::vector<Segment> segments;
};

struct WhizConfig {
    bool aimEnabled = true;
    // 手搓模式：业务功能不依赖热键，按勾选持续运行（仍需设备连接）
    bool manualModeEnabled = false;
    bool manualContinuousAim = false;     // 持续自瞄
    bool manualContinuousTrigger = false; // 持续扳机
    bool manualRecoil = false;            // 手搓压枪（扳机执行中联动）
    bool manualRequireCrosshairHit = true; // 手搓动作是否要求找色命中
    int aimButton = 2;
    int aimButton2 = 0;
    int aimButton3 = 0;
    int aimButton4 = 0;
    int aimButton5 = 0;
    // 多键同时按下时的优先级：0=最后按下优先，1=最先按下优先，2=列表顺序优先(1->5)
    int aimMultiKeyPriorityMode = 0;
    bool useUnifiedParams = true;
    bool showFov = true;
    /// 找色：扫描半径圆（与自瞄中心一致）
    bool showCrosshairScanRange = true;
    /// 找色：命中点加强显示（十字线）
    bool showCrosshairHitMarker = true;
    int aimRangePercent = 50;
    bool dynamicRangeEnabled = false;
    int dynamicRangeMaxXPercent = 50;
    int dynamicRangeMaxYPercent = 50;
    int dynamicRangeMinXPercent = 20;
    int dynamicRangeMinYPercent = 20;
    int dynamicRangeRecoverDelayMs = 200;
    int aimDelayMs = 0;
    bool dynamicDelayEnabled = false;

    bool pidEnabled = true;
    /// 0=Whiz内置，1=复杂模式，2=动态阈值，3=微分预测，4=锁死PID，5=Axiom（UI：自适应控制器），6=积分分离PID
    int pidAlgorithm = 0;
    float pX = 0.3f;
    float iX = 0.1f;
    float dX = 0.1f;
    float pY = 0.3f;
    float iY = 0.1f;
    float dY = 0.1f;
    float adaptiveStrength = 0.5f;
    float velocityGain = 0.3f;
    WhizDynamicThresholdPidConfig dynamicThresholdPid;
    WhizDiffPredictPidConfig diffPredictPid;
    WhizLockPidConfig lockPid;
    WhizAxiomPidConfig axiomPid;
    WhizOpenSourcePidConfig openSourcePid;

    int maxPixels = 15;
    WhizComplexPidConfig complexPid;
    int targetStickiness = 30;

    bool lockOnEnabled = false;
    int lockOnDistance = 10;
    float lockOnMultiplier = 3.0f;

    bool debounceEnabled = false;
    int debounceSize = 3;
    bool subPixelEnabled = true;
    WhizKalmanConfig kalman;
    WhizDelayCompConfig delayComp;
    WhizPipelineConfig pipeline;

    WhizMouseDeadzoneConfig deadzone;
    WhizHumanizeConfig humanize;

    bool autoCaptureEnabled = false;
    int autoCaptureDelayMs = 1000;
    int autoCaptureCropSize = 640;
    std::string autoCaptureDir = "D:/caiji/";
    std::vector<int> autoCaptureClassIds;

    WhizCrosshairFinderConfig crosshairFinder;
    // 三级目标筛选
    int priorityClassId = 0;
    float priorityYMin = 0.2f;
    float priorityYMax = 0.8f;
    float priorityMinConf = 0.35f;
    int lagClassId = 1;
    float lagYMin = 0.0f;
    float lagYMax = 0.2f;
    float lagMinConf = 0.30f;
    int otherClassId = 2;
    float otherYMin = 0.0f;
    float otherYMax = 1.0f;
    float otherMinConf = 0.20f;
    int headFreezeMs = 180;
    bool showTierDebug = false;
    std::unordered_map<std::string, std::unordered_map<int, WhizClassConfig>> modelClassConfigs;
    std::string currentModelName = "default";
    std::unordered_map<int, WhizButtonAimParams> buttonParams;

    WhizDeviceType deviceType = WhizDeviceType::SendInput;
    /// MAKCU：默认留空则连接时自动扫描 CH340/CH343；填写 COM3 或数字则只连该口。
    std::string serialPort;
    int baudRate = 115200;
    /// 为 true 时目标线速率为 4M（魔包切换）；为 false 时使用 baudRate（连接仍先以 115200 握手再切到目标波特）。
    bool makcuUpgrade4MBaud = false;
    std::string netHost = "192.168.1.10";
    int netPort = 1000;
    std::string netUuid = "25ABDBB2";
    std::string dhzHost = "192.168.8.88";
    int dhzPort = 1000;
    int dhzRandom = 100;

    WhizPlbRecoilConfig plbRecoil;
    /// 为 true 且 plbRecoilWeaponFile 非空时使用 Firearm 弹道曲线；否则使用简易压枪
    bool ballisticRecoilUseFile = true;
    /// 当前武器曲线文件名，位于插件目录下 Firearm 文件夹；空字符串表示简易压枪模式
    std::string plbRecoilWeaponFile = "default.json";
    WhizPlbTrackConfig plbTrack;

    int simpleRecoilTotalPx = 2000;
    int simpleRecoilStartDelayMs = 15;
    int simpleRecoilStepPx = 1;
    bool simpleRecoilOnlyWhenLocked = false;
    bool blockYWhileFiring = false;
    int blockYDelayMs = 0;
    int aimXOffsetPx = 0;

    bool useUnifiedRecoilParams = true;
    std::unordered_map<int, WhizRecoilParams> recoilByButton;

    WhizTriggerConfig trigger;
    bool useUnifiedTriggerParams = true;
    /// 统一扳机数值时：自瞄槽 1..5 各自是否允许自动扳机（分槽勾选）
    bool triggerUnifiedSlotEnabled[5] = { true, true, true, true, true };
    std::unordered_map<int, WhizTriggerConfig> triggerByButton;

    WhizMacroConfig macro;
    bool useUnifiedMacroParams = true;
    std::unordered_map<int, WhizMacroConfig> macroByButton;

    bool uiWindowPosSaved = false;
    float uiWindowPosX = 0.0f;
    float uiWindowPosY = 0.0f;
};

struct WhizTargetBox {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    int classId = 0;
    float score = 0.0f;
};

struct WhizAimResult {
    bool shouldMove = false;
    int moveX = 0;
    int moveY = 0;
    float targetX = 0;
    float targetY = 0;
    float errorX = 0;
    float errorY = 0;
    // 实时有效范围（百分比）；动态范围开启时会在 max/min 间切换
    float aimRangePctX = 0.0f;
    float aimRangePctY = 0.0f;
    bool dynamicRangeActive = false;
};

struct WhizMoveCmd {
    int dx = 0;
    int dy = 0;
    unsigned long long tsMs = 0;
};

struct WhizRuntimeStats {
    std::atomic<unsigned long long> frameCount{0};
    std::atomic<unsigned long long> moveCmdCount{0};
    std::atomic<unsigned long long> sentCmdCount{0};
    std::atomic<unsigned long long> droppedCmdCount{0};
    std::atomic<unsigned long long> serialRxCount{0};
    std::atomic<unsigned long long> heartbeatCount{0};
    std::atomic<unsigned long long> errorCount{0};
};
