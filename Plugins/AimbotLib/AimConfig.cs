using Newtonsoft.Json;

namespace AimbotLib;

/// <summary>
/// 单个类别的配置
/// </summary>
public class ClassConfig
{
    /// <summary>
    /// 类别ID
    /// </summary>
    public int ClassId { get; set; }

    /// <summary>
    /// 类别名称
    /// </summary>
    public string ClassName { get; set; } = "";

    /// <summary>
    /// 是否启用此类别
    /// </summary>
    public bool Enabled { get; set; } = true;

    /// <summary>
    /// 优先级 (数值越大优先级越高)
    /// </summary>
    public int Priority { get; set; } = 0;

    /// <summary>
    /// Y轴偏移比例 (0-1, 0=底部, 0.5=中心, 1=顶部) - 默认值
    /// </summary>
    public float Location { get; set; } = 0.5f;

    /// <summary>
    /// 是否启用按键独立Y轴偏移
    /// </summary>
    public bool UseButtonLocations { get; set; } = false;

    /// <summary>
    /// 按键独立Y轴偏移 (按键类型 -> Location)
    /// 按键类型: 1=触发按键1, 2=触发按键2, 3=扳机按键
    /// </summary>
    public Dictionary<int, float>? ButtonLocations { get; set; }

    /// <summary>
    /// 获取指定按键的Y轴偏移
    /// </summary>
    /// <param name="buttonType">按键类型: 1=触发按键1, 2=触发按键2, 3=扳机按键</param>
    /// <returns>Y轴偏移值</returns>
    public float GetLocationForButton(int buttonType)
    {
        if (UseButtonLocations && ButtonLocations != null && ButtonLocations.TryGetValue(buttonType, out var loc))
            return loc;
        return Location;
    }

    /// <summary>
    /// 设置指定按键的Y轴偏移
    /// </summary>
    public void SetLocationForButton(int buttonType, float location)
    {
        ButtonLocations ??= new Dictionary<int, float>();
        ButtonLocations[buttonType] = location;
    }

    /// <summary>
    /// 初始化按键独立Y轴（如果未初始化）
    /// </summary>
    public void EnsureButtonLocations()
    {
        if (ButtonLocations == null)
        {
            ButtonLocations = new Dictionary<int, float>
            {
                { 1, Location }, // 触发按键1
                { 2, Location }, // 触发按键2
                { 3, Location }  // 扳机按键
            };
        }
    }

    /// <summary>
    /// 扳机X轴阈值 (0-1)
    /// </summary>
    public float TriggerThresholdX { get; set; } = 0.5f;

    /// <summary>
    /// 扳机Y轴阈值 (0-1)
    /// </summary>
    public float TriggerThresholdY { get; set; } = 0.5f;

    /// <summary>
    /// 是否允许触发按键1瞄准此类别
    /// </summary>
    public bool EnableForButton1 { get; set; } = true;

    /// <summary>
    /// 是否允许触发按键2瞄准此类别
    /// </summary>
    public bool EnableForButton2 { get; set; } = true;

    /// <summary>
    /// 是否允许扳机瞄准此类别
    /// </summary>
    public bool EnableForTrigger { get; set; } = true;
}

/// <summary>
/// 按键独立自瞄参数
/// </summary>
public class ButtonAimParams
{
    /// <summary>
    /// 按键ID (1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2, 6=扳机)
    /// </summary>
    public int ButtonId { get; set; }

    /// <summary>
    /// 按键名称（用于显示）
    /// </summary>
    public string ButtonName { get; set; } = "";

    #region PID参数
    public bool PidEnabled { get; set; } = true;
    public float P_X { get; set; } = 0.3f;
    public float I_X { get; set; } = 0.1f;
    public float D_X { get; set; } = 0.1f;
    public float P_Y { get; set; } = 0.3f;
    public float I_Y { get; set; } = 0.1f;
    public float D_Y { get; set; } = 0.1f;
    public float AdaptiveStrength { get; set; } = 0.5f;
    public float VelocityGain { get; set; } = 0.3f;
    #endregion

    #region 限制参数
    public int MaxPixels { get; set; } = 15;
    public int EffectiveRangePercent { get; set; } = 50;
    public int TargetStickiness { get; set; } = 30;
    #endregion

    #region 锁死参数
    public bool LockOnEnabled { get; set; } = false;
    public int LockOnDistance { get; set; } = 10;
    public float LockOnMultiplier { get; set; } = 3.0f;
    #endregion

    #region 防抖参数
    public bool DebounceEnabled { get; set; } = false;
    public int DebounceSize { get; set; } = 3;
    #endregion

    #region 其他参数
    public bool SubPixelEnabled { get; set; } = true;
    public float Location { get; set; } = 0.75f;
    #endregion

    /// <summary>
    /// 从主配置复制参数
    /// </summary>
    public void CopyFrom(AimConfig config)
    {
        PidEnabled = config.PidEnabled;
        P_X = config.P_X;
        I_X = config.I_X;
        D_X = config.D_X;
        P_Y = config.P_Y;
        I_Y = config.I_Y;
        D_Y = config.D_Y;
        AdaptiveStrength = config.AdaptiveStrength;
        VelocityGain = config.VelocityGain;
        MaxPixels = config.MaxPixels;
        EffectiveRangePercent = config.EffectiveRangePercent;
        TargetStickiness = config.TargetStickiness;
        LockOnEnabled = config.LockOnEnabled;
        LockOnDistance = config.LockOnDistance;
        LockOnMultiplier = config.LockOnMultiplier;
        DebounceEnabled = config.DebounceEnabled;
        DebounceSize = config.DebounceSize;
        SubPixelEnabled = config.SubPixelEnabled;
        Location = config.Location;
    }

    /// <summary>
    /// 应用参数到主配置（临时覆盖）
    /// </summary>
    public void ApplyTo(AimConfig config)
    {
        config.PidEnabled = PidEnabled;
        config.P_X = P_X;
        config.I_X = I_X;
        config.D_X = D_X;
        config.P_Y = P_Y;
        config.I_Y = I_Y;
        config.D_Y = D_Y;
        config.AdaptiveStrength = AdaptiveStrength;
        config.VelocityGain = VelocityGain;
        config.MaxPixels = MaxPixels;
        config.EffectiveRangePercent = EffectiveRangePercent;
        config.TargetStickiness = TargetStickiness;
        config.LockOnEnabled = LockOnEnabled;
        config.LockOnDistance = LockOnDistance;
        config.LockOnMultiplier = LockOnMultiplier;
        config.DebounceEnabled = DebounceEnabled;
        config.DebounceSize = DebounceSize;
        config.SubPixelEnabled = SubPixelEnabled;
        config.Location = Location;
    }
}

/// <summary>
/// 瞄准配置类
/// </summary>
public class AimConfig
{
    #region PID参数
    /// <summary>
    /// 是否启用PID算法
    /// </summary>
    public bool PidEnabled { get; set; } = true;

    /// <summary>
    /// X轴比例系数
    /// </summary>
    public float P_X { get; set; } = 0.3f;

    /// <summary>
    /// X轴积分系数
    /// </summary>
    public float I_X { get; set; } = 0.1f;

    /// <summary>
    /// X轴微分系数
    /// </summary>
    public float D_X { get; set; } = 0.1f;

    /// <summary>
    /// Y轴比例系数
    /// </summary>
    public float P_Y { get; set; } = 0.3f;

    /// <summary>
    /// Y轴积分系数
    /// </summary>
    public float I_Y { get; set; } = 0.1f;

    /// <summary>
    /// Y轴微分系数
    /// </summary>
    public float D_Y { get; set; } = 0.1f;

    /// <summary>
    /// 自适应强度 (0-1, 0=关闭自适应, 1=最大自适应)
    /// </summary>
    public float AdaptiveStrength { get; set; } = 0.5f;

    /// <summary>
    /// 速度补偿增益 (0-1, 0=关闭速度补偿)
    /// </summary>
    public float VelocityGain { get; set; } = 0.3f;
    #endregion

    #region 限制参数
    /// <summary>
    /// 最大移动像素
    /// </summary>
    public int MaxPixels { get; set; } = 15;

    /// <summary>
    /// 有效范围百分比 (10-100, 画面百分比)
    /// </summary>
    public int EffectiveRangePercent { get; set; } = 50;
    
    /// <summary>
    /// 目标粘性 (0-100, 百分比)
    /// 当前目标的"粘性"，其他目标需要比当前目标近这个百分比才会切换
    /// 例如: 30 表示新目标需要比当前目标近30%才会切换
    /// </summary>
    public int TargetStickiness { get; set; } = 30;
    #endregion

    #region 锁死参数
    /// <summary>
    /// 是否启用自瞄锁死（接近目标时加速锁定）
    /// </summary>
    public bool LockOnEnabled { get; set; } = false;

    /// <summary>
    /// 锁死触发距离（像素），当偏移量小于此值时触发锁死
    /// </summary>
    public int LockOnDistance { get; set; } = 10;

    /// <summary>
    /// 锁死速度倍率（1-10），触发锁死时的移动速度倍率
    /// </summary>
    public float LockOnMultiplier { get; set; } = 3.0f;
    #endregion

    #region 防抖参数
    /// <summary>
    /// 是否启用防抖
    /// </summary>
    public bool DebounceEnabled { get; set; } = false;

    /// <summary>
    /// 防抖阈值大小
    /// </summary>
    public int DebounceSize { get; set; } = 3;
    #endregion

    #region 亚像素参数
    /// <summary>
    /// 是否启用亚像素累积（精确模式）
    /// </summary>
    public bool SubPixelEnabled { get; set; } = true;
    #endregion

    #region 目标选择参数
    /// <summary>
    /// 垂直偏移比例 (0-1) - 默认值，当类别没有单独配置时使用
    /// </summary>
    public float Location { get; set; } = 0.75f;
    #endregion

    #region 类别配置
    /// <summary>
    /// 按模型名称存储的类别配置 (模型名称 -> 类别ID -> 配置)
    /// </summary>
    public Dictionary<string, Dictionary<int, ClassConfig>> ModelClassConfigs { get; set; } = new();
    
    /// <summary>
    /// 当前模型名称
    /// </summary>
    [JsonIgnore]
    public string CurrentModelName { get; set; } = "";

    /// <summary>
    /// 获取当前模型的类别配置字典
    /// </summary>
    [JsonIgnore]
    public Dictionary<int, ClassConfig> CurrentClassConfigs
    {
        get
        {
            if (string.IsNullOrEmpty(CurrentModelName)) return new();
            return ModelClassConfigs.TryGetValue(CurrentModelName, out var configs) ? configs : new();
        }
    }

    /// <summary>
    /// 获取指定类别的配置，如果不存在则返回null
    /// </summary>
    public ClassConfig? GetClassConfig(int classId)
    {
        if (string.IsNullOrEmpty(CurrentModelName)) return null;
        if (!ModelClassConfigs.TryGetValue(CurrentModelName, out var configs)) return null;
        return configs.TryGetValue(classId, out var cfg) ? cfg : null;
    }

    /// <summary>
    /// 设置或更新类别配置
    /// </summary>
    public void SetClassConfig(int classId, ClassConfig config)
    {
        if (string.IsNullOrEmpty(CurrentModelName)) return;
        if (!ModelClassConfigs.ContainsKey(CurrentModelName))
            ModelClassConfigs[CurrentModelName] = new();
        config.ClassId = classId;
        ModelClassConfigs[CurrentModelName][classId] = config;
    }

    /// <summary>
    /// 初始化类别配置（当模型加载时调用）
    /// </summary>
    public void InitClassConfigs(string modelName, IReadOnlyList<string> classNames)
    {
        CurrentModelName = modelName;
        
        if (!ModelClassConfigs.ContainsKey(modelName))
            ModelClassConfigs[modelName] = new();
        
        var configs = ModelClassConfigs[modelName];
        
        for (int i = 0; i < classNames.Count; i++)
        {
            if (!configs.ContainsKey(i))
            {
                configs[i] = new ClassConfig
                {
                    ClassId = i,
                    ClassName = classNames[i],
                    Enabled = true,
                    Priority = 0,
                    Location = Location,
                    TriggerThresholdX = TriggerThresholdX,
                    TriggerThresholdY = TriggerThresholdY
                };
            }
            else
            {
                // 更新类别名称（可能模型变了）
                configs[i].ClassName = classNames[i];
            }
        }
    }
    
    /// <summary>
    /// 兼容旧版：无模型名称时的初始化
    /// </summary>
    public void InitClassConfigs(IReadOnlyList<string> classNames)
    {
        InitClassConfigs(CurrentModelName, classNames);
    }
    #endregion

    #region 触发按键
    /// <summary>
    /// 触发按键1 (0=无, 1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2)
    /// </summary>
    public int AimButton { get; set; } = 1;

    /// <summary>
    /// 触发按键2 (0=无, 1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2)
    /// </summary>
    public int AimButton2 { get; set; } = 0;

    /// <summary>
    /// 持续自瞄模式（不需要按键，识别到目标直接自瞄）
    /// </summary>
    public bool ContinuousAim { get; set; } = false;

    /// <summary>
    /// 持续扳机模式（不需要按键，识别到目标直接开枪，不进行自瞄）
    /// </summary>
    public bool ContinuousTrigger { get; set; } = false;

    /// <summary>
    /// 是否使用统一参数（false时每个按键使用独立参数）
    /// </summary>
    public bool UseUnifiedParams { get; set; } = true;

    /// <summary>
    /// 按键独立参数 (按键ID -> 参数)
    /// 按键ID: 1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2, 6=扳机
    /// </summary>
    public Dictionary<int, ButtonAimParams> ButtonParams { get; set; } = new();

    /// <summary>
    /// 获取指定按键的参数，如果不存在则创建默认参数
    /// </summary>
    public ButtonAimParams GetButtonParams(int buttonId)
    {
        if (!ButtonParams.TryGetValue(buttonId, out var param))
        {
            param = new ButtonAimParams
            {
                ButtonId = buttonId,
                ButtonName = GetButtonName(buttonId)
            };
            param.CopyFrom(this); // 从主配置复制默认值
            ButtonParams[buttonId] = param;
        }
        return param;
    }

    /// <summary>
    /// 初始化所有按键的独立参数
    /// </summary>
    public void InitButtonParams()
    {
        for (int i = 1; i <= 6; i++)
        {
            if (!ButtonParams.ContainsKey(i))
            {
                var param = new ButtonAimParams
                {
                    ButtonId = i,
                    ButtonName = GetButtonName(i)
                };
                param.CopyFrom(this);
                ButtonParams[i] = param;
            }
        }
    }

    /// <summary>
    /// 获取按键名称
    /// </summary>
    public static string GetButtonName(int buttonId) => buttonId switch
    {
        1 => "左键",
        2 => "右键",
        3 => "中键",
        4 => "侧键1",
        5 => "侧键2",
        6 => "扳机",
        _ => "未知"
    };
    #endregion

    #region 扳机参数
    /// <summary>
    /// 扳机触发按键 (0=无, 1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2)
    /// </summary>
    public int TriggerButton { get; set; } = 0;

    /// <summary>
    /// 扳机开枪频率 (毫秒)
    /// </summary>
    public int TriggerInterval { get; set; } = 100;

    /// <summary>
    /// 扳机X轴阈值 (0-1, 中心点距离目标框边缘的比例)
    /// </summary>
    public float TriggerThresholdX { get; set; } = 0.5f;

    /// <summary>
    /// 扳机Y轴阈值 (0-1, 中心点距离目标框边缘的比例)
    /// </summary>
    public float TriggerThresholdY { get; set; } = 0.5f;

    /// <summary>
    /// 首次开枪延迟 (毫秒，进入阈值区域后等待多久才开枪)
    /// </summary>
    public int TriggerFirstDelay { get; set; } = 50;
    #endregion

    #region Y轴解锁参数
    /// <summary>
    /// 是否启用开枪时解锁Y轴
    /// </summary>
    public bool UnlockYEnabled { get; set; } = false;

    /// <summary>
    /// 按下左键后多少毫秒解锁Y轴
    /// </summary>
    public int UnlockYDelay { get; set; } = 100;
    #endregion

    #region 压枪参数
    /// <summary>
    /// 是否启用压枪
    /// </summary>
    public bool RecoilEnabled { get; set; } = false;

    /// <summary>
    /// 压枪模式 (0=持续下拉, 1=两段式, 2=Lua脚本)
    /// </summary>
    public int RecoilMode { get; set; } = 0;

    /// <summary>
    /// 持续下拉速度 (像素/帧，用于模式0和模式1的第二阶段)
    /// </summary>
    public float RecoilSpeed { get; set; } = 1.0f;

    /// <summary>
    /// 首发下拉量 (像素，仅模式1使用)
    /// </summary>
    public float RecoilFirstPull { get; set; } = 5.0f;

    /// <summary>
    /// 首发下拉持续时间 (毫秒，仅模式1使用)
    /// </summary>
    public int RecoilFirstDuration { get; set; } = 100;

    /// <summary>
    /// 压枪触发按键 (0=无/跟随开枪, 1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2)
    /// </summary>
    public int RecoilButton { get; set; } = 0;

    /// <summary>
    /// 压枪启动延迟 (毫秒，按下按键后多久开始压枪)
    /// </summary>
    public int RecoilStartDelay { get; set; } = 0;

    /// <summary>
    /// 压枪触发条件 (0=自由压枪, 1=仅自瞄时压枪)
    /// </summary>
    public int RecoilTriggerMode { get; set; } = 0;

    /// <summary>
    /// 射击间隔 (毫秒，用于Lua脚本计算射击次数)
    /// </summary>
    public int RecoilShotInterval { get; set; } = 100;

    /// <summary>
    /// 当前加载的Lua脚本路径
    /// </summary>
    public string RecoilLuaScript { get; set; } = "";
    #endregion

    #region 背闪参数
    /// <summary>
    /// 是否启用背闪
    /// </summary>
    public bool FlashEnabled { get; set; } = false;

    /// <summary>
    /// 背闪触发类别ID (-1=未设置)
    /// </summary>
    public int FlashClassId { get; set; } = -1;

    /// <summary>
    /// 背闪方向模式 (0=自动判断, 1=固定左, 2=固定右)
    /// </summary>
    public int FlashDirectionMode { get; set; } = 0;

    /// <summary>
    /// 背闪移动距离 (像素)
    /// </summary>
    public int FlashDistance { get; set; } = 500;

    /// <summary>
    /// 是否启用自动回移
    /// </summary>
    public bool FlashAutoReturn { get; set; } = true;

    /// <summary>
    /// 背闪回移延迟 (毫秒)
    /// </summary>
    public int FlashReturnDelay { get; set; } = 500;

    /// <summary>
    /// 背闪冷却时间 (毫秒，防止连续触发)
    /// </summary>
    public int FlashCooldown { get; set; } = 2000;
    #endregion

    #region 序列化方法
    /// <summary>
    /// 序列化为JSON字符串
    /// </summary>
    public string ToJson()
    {
        return JsonConvert.SerializeObject(this, Formatting.Indented);
    }

    /// <summary>
    /// 从JSON字符串反序列化
    /// </summary>
    public static AimConfig? FromJson(string json)
    {
        return JsonConvert.DeserializeObject<AimConfig>(json);
    }

    /// <summary>
    /// 保存到文件
    /// </summary>
    public void SaveToFile(string path)
    {
        File.WriteAllText(path, ToJson());
    }

    /// <summary>
    /// 从文件加载
    /// </summary>
    public static AimConfig? LoadFromFile(string path)
    {
        if (!File.Exists(path)) return null;
        return FromJson(File.ReadAllText(path));
    }
    #endregion
}
