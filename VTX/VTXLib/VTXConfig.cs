using Newtonsoft.Json;
using Newtonsoft.Json.Converters;
using Newtonsoft.Json.Linq;
using VTXLib.Models;

namespace VTXLib;

/// <summary>
/// 准心找色配置
/// </summary>
public class CrosshairFinderConfig
{
    /// <summary>是否启用找色</summary>
    public bool Enabled { get; set; } = false;
    /// <summary>找色半径（像素），以屏幕中心为圆心，只匹配圆形范围内的像素</summary>
    public int ScanRadius { get; set; } = 30;
    /// <summary>最少匹配像素数，低于此值视为未找到</summary>
    public int MinMatchPixels { get; set; } = 3;
    /// <summary>色段列表</summary>
    public List<ColorSegment> Segments { get; set; } = new();

    /// <summary>开镜判断：启用后只有按住自瞄触发键（开镜键）时才进行找色偏移，腰射时基准回屏幕中心</summary>
    public bool ScopeCheckEnabled { get; set; } = false;
}

[JsonConverter(typeof(StringEnumConverter))]
public enum DeviceType { SendInput, MAKCU, Net, DhzBox }

/// <summary>鼠标死区（范围/时间模式；硬件屏蔽依赖盒端能力）</summary>
public class MouseDeadzoneConfig
{
    /// <summary>与「统一参数」同开关联动（设备页手搓/统一开关）</summary>
    public bool UnifiedParams { get; set; } = true;
    public bool Enabled { get; set; }
    /// <summary>0=范围模式 1=时间模式</summary>
    public int Mode { get; set; }
    /// <summary>范围模式：内矩形相对检测框缩放百分比</summary>
    public int RangePercent { get; set; } = 50;
    /// <summary>时间模式：延迟毫秒</summary>
    public int TimeDelayMs { get; set; }
}

/// <summary>目标跟踪与切换（plankton 规则：冷却、IoU、最近准星等）</summary>
public class PlanktonTrackConfig
{
    public bool Enabled { get; set; }
    public int TargetSwitchCooldownMs { get; set; } = 100;
    public int TargetSwitchLeadPercent { get; set; }
    public bool PreferNearestCrosshair { get; set; }
    public int MaxMissFrames { get; set; } = 8;
    public int KeepLockedMiss { get; set; } = 12;
    public float MinIou { get; set; } = 0.1f;
    public float MaxNormDist { get; set; } = 0.35f;
}

public class SimpleRecoilConfig
{
    public bool Enabled { get; set; }
    public bool UseFirearmFile { get; set; }
    public string FirearmFile { get; set; } = "";
    public int TotalLengthPx { get; set; } = 400;
    public int DelayMs { get; set; }
    public float StrengthPxPerFrame { get; set; } = 2f;
    public bool OnlyWhenTargetLocked { get; set; } = true;
}

public class SimpleTriggerConfig
{
    public bool UnifiedParams { get; set; } = true;
    public bool Enabled { get; set; }
    public int RangePercent { get; set; } = 50;
    public int CooldownMs { get; set; } = 120;
}

/// <summary>多功能 / 闪避 / 透视（配置项；由宿主与后续版本接入）</summary>
public class FeatureStubConfig
{
    public bool MultiFunctionEnabled { get; set; }
    public bool AutoDodgeEnabled { get; set; }
    public bool EspEnabled { get; set; }
}

/// <summary>
/// 单个目标类别配置
/// </summary>
public class ClassConfig
{
    public int ClassId { get; set; }
    public string ClassName { get; set; } = "";
    public bool Enabled { get; set; } = true;
    /// <summary>优先级（数值越大越优先）</summary>
    public int Priority { get; set; } = 0;
    /// <summary>Y轴偏移比例（0=底部, 0.5=中心, 1=顶部）</summary>
    public float Location { get; set; } = 0.75f;
}

/// <summary>
/// 瞄准与设备参数（WhizKid 参数模型，C# 宿主实现）
/// </summary>
public class AimConfig
{
    #region PID参数
    public bool PidEnabled { get; set; } = true;
    public float P_X { get; set; } = 0.3f;
    public float I_X { get; set; } = 0.1f;
    public float D_X { get; set; } = 0.1f;
    public float P_Y { get; set; } = 0.3f;
    public float I_Y { get; set; } = 0.1f;
    public float D_Y { get; set; } = 0.1f;
    /// <summary>自适应强度 (0=关闭, 1=最大)</summary>
    public float AdaptiveStrength { get; set; } = 0.5f;
    /// <summary>速度补偿增益 (0=关闭)</summary>
    public float VelocityGain { get; set; } = 0.3f;
    #endregion

    #region 限制参数
    public int MaxPixels { get; set; } = 15;
    /// <summary>自瞄有效范围占画面百分比 (10-100)</summary>
    public int AimRangePercent { get; set; } = 50;
    /// <summary>目标粘性 (0-100%)，新目标需近这个百分比才切换</summary>
    public int TargetStickiness { get; set; } = 30;
    #endregion

    #region LockOn锁死
    public bool LockOnEnabled { get; set; } = false;
    public int LockOnDistance { get; set; } = 10;
    public float LockOnMultiplier { get; set; } = 3.0f;
    #endregion

    #region 防抖
    public bool DebounceEnabled { get; set; } = false;
    public int DebounceSize { get; set; } = 3;
    #endregion

    #region 亚像素
    public bool SubPixelEnabled { get; set; } = true;
    #endregion

    #region 目标选择
    /// <summary>垂直偏移比例 (0-1)，0=底部, 0.5=中心, 1=顶部</summary>
    public float Location { get; set; } = 0.75f;
    #endregion

    #region 卡尔曼多目标关联（匈牙利匹配）
    /// <summary>启用卡尔曼 + 匈牙利多目标轨迹（关闭则用粘性锁定）</summary>
    public bool KalmanTrackEnabled { get; set; }
    /// <summary>轨迹最大连续丢失帧数</summary>
    public int KalmanMaxLostFrames { get; set; } = 3;
    /// <summary>轨迹最少连续命中帧数</summary>
    public int KalmanMinHits { get; set; } = 1;
    /// <summary>帧间匹配距离阈值（像素）</summary>
    public float KalmanMatchThresholdPx { get; set; } = 80f;
    /// <summary>速度预测提前量（帧），0 关闭</summary>
    public float KalmanVelocityLeadFrames { get; set; }
    /// <summary>卡尔曼过程噪声 Q</summary>
    public float KalmanProcessNoiseQ { get; set; } = 0.01f;
    /// <summary>卡尔曼测量噪声 R</summary>
    public float KalmanMeasurementNoiseR { get; set; } = 0.1f;
    #endregion

    #region 准心找色
    public CrosshairFinderConfig CrosshairFinder { get; set; } = new();
    #endregion

    #region 触发按键（索引对齐 UI：0无 1左 2右 3中 4侧1 5侧2 6Shift）
    public int AimKey { get; set; } = 2;
    public int AimButton2 { get; set; }
    public int AimButton3 { get; set; }
    public int AimButton4 { get; set; }
    public int AimButton5 { get; set; }
    /// <summary>0 最后按下优先 1 最先按下优先 2 列表顺序</summary>
    public int AimMultiKeyPriorityMode { get; set; }
    /// <summary>统一自瞄参数；关闭时 UI 保留按键独立页（算法仍用当前全局表）</summary>
    public bool AimUseUnifiedParams { get; set; } = true;
    public bool ShowFov { get; set; } = true;
    public bool ShowCrosshair { get; set; }
    public bool DynamicRangeEnabled { get; set; }
    public int DynamicRangeMaxXPercent { get; set; } = 100;
    public int DynamicRangeMaxYPercent { get; set; } = 100;
    public int DynamicRangeMinXPercent { get; set; } = 30;
    public int DynamicRangeMinYPercent { get; set; } = 30;
    public int DynamicRangeRecoverDelayMs { get; set; }
    /// <summary>瞄准延迟（ms），按下触发键后等待此时间才开始自瞄，0=立即</summary>
    public int AimDelay { get; set; } = 0;
    /// <summary>动态延迟：启用后每次按键时在瞄准延迟基础上随机 ±10ms，增加拟人化</summary>
    public bool DynamicDelayEnabled { get; set; } = false;
    /// <summary>状态延迟：在动态延迟基础上再随机 0~N ms（WhizKid 对齐）</summary>
    public int StatusJitterMaxMs { get; set; }
    /// <summary>单帧最多移动 1 像素（对齐 WhizKid 仅一步）</summary>
    public bool OneStepOnly { get; set; }
    /// <summary>PID 算法选择；非 0 时仍使用内置 PID 步进（扩展位）</summary>
    public int PidAlgorithm { get; set; }
    #endregion

    #region 鼠标死区 / 跟踪 / 压枪 / 扳机 / 辅助
    public MouseDeadzoneConfig MouseDeadzone { get; set; } = new();
    public PlanktonTrackConfig PlanktonTrack { get; set; } = new();
    public SimpleRecoilConfig Recoil { get; set; } = new();
    public SimpleTriggerConfig Trigger { get; set; } = new();
    public FeatureStubConfig Features { get; set; } = new();
    #endregion

    #region 类别配置
    public List<ClassConfig> Classes { get; set; } = new()
    {
        new ClassConfig { ClassId = 0, ClassName = "head", Enabled = true, Priority = 2, Location = 0.75f },
        new ClassConfig { ClassId = 1, ClassName = "body", Enabled = true, Priority = 1, Location = 0.5f }
    };

    public ClassConfig? GetClassConfig(int classId)
        => Classes.Find(c => c.ClassId == classId);
    #endregion

    #region 设备配置
    [JsonConverter(typeof(StringEnumConverter))]
    public DeviceType Device { get; set; } = DeviceType.SendInput;
    public string NetHost { get; set; } = "127.0.0.1";
    public int NetPort { get; set; } = 9527;
    public string SerialPort { get; set; } = "COM3";
    public int BaudRate { get; set; } = 115200;
    #endregion

    #region 序列化
    public static AimConfig Load(string path)
    {
        if (!File.Exists(path)) return new AimConfig();
        var json = File.ReadAllText(path);
        if (string.IsNullOrWhiteSpace(json)) return new AimConfig();
        var jo = JObject.Parse(json);
        static void Move(JObject o, string from, string to)
        {
            if (o[from] == null || o[to] != null) return;
            o[to] = o[from];
            o.Remove(from);
        }
        Move(jo, "EffectiveRangePercent", "AimRangePercent");
        Move(jo, "FovRadius", "_deprecatedFovRadius");
        Move(jo, "SortEnabled", "KalmanTrackEnabled");
        Move(jo, "SortMaxAge", "KalmanMaxLostFrames");
        Move(jo, "SortMinHits", "KalmanMinHits");
        Move(jo, "SortMatchThreshold", "KalmanMatchThresholdPx");
        Move(jo, "SortVelocityLeadFrames", "KalmanVelocityLeadFrames");
        Move(jo, "SortKalmanQ", "KalmanProcessNoiseQ");
        Move(jo, "SortKalmanR", "KalmanMeasurementNoiseR");
        jo.Remove("_deprecatedFovRadius");
        return JsonConvert.DeserializeObject<AimConfig>(jo.ToString()) ?? new AimConfig();
    }

    public void Save(string path)
    {
        var json = JsonConvert.SerializeObject(this, Formatting.Indented);
        File.WriteAllText(path, json);
    }
    #endregion
}
