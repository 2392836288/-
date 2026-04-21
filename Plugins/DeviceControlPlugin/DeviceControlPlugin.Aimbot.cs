using AimbotLib;
using AimbotLib.Models;
using VortexVisual.Models;

namespace DeviceControlPlugin;

/// <summary>
/// 设备控制插件 - 自瞄逻辑
/// </summary>
public partial class DeviceControlPlugin
{
    // 控制配置
    private bool _aimEnabled;
    
    // 目标锁定状态
    private Detection? _lockedTarget = null;
    private float _lockedTargetDist = float.MaxValue;
    
    // Y轴解锁状态
    private DateTime _leftButtonDownTime = DateTime.MinValue;
    private bool _wasLeftButtonDown = false;
    
    // 控制属性 - 自瞄开关自动控制监听
    public bool AimEnabled
    {
        get => _aimEnabled;
        set
        {
            if (_aimEnabled == value) return;
            
            if (value && !IsVersionValid())
            {
                _host?.ShowStatus("[设备控制] 版本验证未通过，无法开启自瞄");
                return;
            }
            
            _aimEnabled = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(AimButtonText));
            
            if (value)
            {
                if (CanListen && IsConnected) StartListening();
            }
            else
            {
                StopListening();
                _pipeline?.Reset();
            }
        }
    }
    
    public string AimButtonText => AimEnabled ? "关闭" : "开启";
    public int AimButton { get => _config.AimButton; set { _config.AimButton = value; OnPropertyChanged(); } }
    public int AimButton2 { get => _config.AimButton2; set { _config.AimButton2 = value; OnPropertyChanged(); } }
    
    // 持续自瞄/扳机模式
    public bool ContinuousAim { get => _config.ContinuousAim; set { _config.ContinuousAim = value; OnPropertyChanged(); } }
    public bool ContinuousTrigger { get => _config.ContinuousTrigger; set { _config.ContinuousTrigger = value; OnPropertyChanged(); } }
    
    // 统一/独立参数切换
    public bool UseUnifiedParams { get => _config.UseUnifiedParams; set { _config.UseUnifiedParams = value; OnPropertyChanged(); OnPropertyChanged(nameof(UseIndependentParams)); } }
    public bool UseIndependentParams => !UseUnifiedParams;
    
    // PID 参数绑定到 AimConfig
    public bool PidEnabled { get => _config.PidEnabled; set { _config.PidEnabled = value; OnPropertyChanged(); } }
    public float P_X { get => _config.P_X; set { _config.P_X = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float I_X { get => _config.I_X; set { _config.I_X = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float D_X { get => _config.D_X; set { _config.D_X = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float P_Y { get => _config.P_Y; set { _config.P_Y = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float I_Y { get => _config.I_Y; set { _config.I_Y = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float D_Y { get => _config.D_Y; set { _config.D_Y = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float AdaptiveStrength { get => _config.AdaptiveStrength; set { _config.AdaptiveStrength = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float VelocityGain { get => _config.VelocityGain; set { _config.VelocityGain = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    
    // 限制参数
    public int MaxPixels { get => _config.MaxPixels; set { _config.MaxPixels = Math.Clamp(value, 1, 500); OnPropertyChanged(); } }
    public int EffectiveRangePercent { get => _config.EffectiveRangePercent; set { _config.EffectiveRangePercent = Math.Clamp(value, 10, 100); OnPropertyChanged(); } }
    public int TargetStickiness { get => _config.TargetStickiness; set { _config.TargetStickiness = Math.Clamp(value, 0, 100); OnPropertyChanged(); } }
    
    // 锁死参数
    public bool LockOnEnabled { get => _config.LockOnEnabled; set { _config.LockOnEnabled = value; OnPropertyChanged(); } }
    public int LockOnDistance { get => _config.LockOnDistance; set { _config.LockOnDistance = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public float LockOnMultiplier { get => _config.LockOnMultiplier; set { _config.LockOnMultiplier = Math.Clamp(value, 1f, 10f); OnPropertyChanged(); } }
    
    // 防抖参数
    public bool DebounceEnabled { get => _config.DebounceEnabled; set { _config.DebounceEnabled = value; OnPropertyChanged(); } }
    public int DebounceSize { get => _config.DebounceSize; set { _config.DebounceSize = Math.Clamp(value, 0, 50); OnPropertyChanged(); } }
    
    // 亚像素参数
    public bool SubPixelEnabled { get => _config.SubPixelEnabled; set { _config.SubPixelEnabled = value; OnPropertyChanged(); } }
    
    // 目标选择参数
    public float Location { get => _config.Location; set { _config.Location = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    
    // Y轴解锁参数
    public bool UnlockYEnabled { get => _config.UnlockYEnabled; set { _config.UnlockYEnabled = value; OnPropertyChanged(); } }
    public int UnlockYDelay { get => _config.UnlockYDelay; set { _config.UnlockYDelay = Math.Clamp(value, 0, 1000); OnPropertyChanged(); } }
    
    /// <summary>
    /// 核心处理逻辑 - 使用 AimPipeline（支持类别优先级和独立配置）
    /// </summary>
    public void OnDetections(IReadOnlyList<Detection> detections, int frameWidth, int frameHeight)
    {
        if (!IsVersionValid()) return;
        
        // 处理压枪（根据触发模式决定）
        bool shouldProcessRecoil = RecoilTriggerMode == 0;
        
        // 处理背闪（独立于自瞄）
        ProcessFlash(detections, frameWidth);
        
        // 检查是否是扳机模式触发
        bool isTriggerButtonPressed = TriggerButton > 0 && IsButtonPressed(TriggerButton);
        
        if (!AimEnabled || !IsConnected || _pipeline == null || detections.Count == 0)
        {
            _lockedTarget = null;
            if (shouldProcessRecoil) ProcessRecoil();
            else ResetRecoilIfReleased();
            return;
        }
        
        // 确定当前激活的按键类型
        bool isButton1Pressed = AimButton > 0 && IsButtonPressed(AimButton);
        bool isButton2Pressed = AimButton2 > 0 && IsButtonPressed(AimButton2);
        bool isTriggerMode = isTriggerButtonPressed;
        bool isAimMode = (AimButton == 0 && AimButton2 == 0) || isButton1Pressed || isButton2Pressed;
        
        // 持续自瞄模式：不需要按键，直接自瞄
        bool isContinuousAimMode = ContinuousAim;
        // 持续扳机模式：不需要按键，直接开枪（不自瞄）
        bool isContinuousTriggerMode = ContinuousTrigger;
        
        // 如果没有任何触发条件，退出
        if (!isAimMode && !isTriggerMode && !isContinuousAimMode && !isContinuousTriggerMode)
        {
            if (shouldProcessRecoil) ProcessRecoil();
            else ResetRecoilIfReleased();
            return;
        }
        
        // 自瞄激活时，无论哪种模式都处理压枪
        ProcessRecoil();
        
        // Y轴解锁逻辑
        bool shouldLockY = true;
        if (UnlockYEnabled)
        {
            bool leftDown = IsButtonPressed(1);
            if (leftDown && !_wasLeftButtonDown)
            {
                _leftButtonDownTime = DateTime.Now;
            }
            else if (!leftDown)
            {
                _leftButtonDownTime = DateTime.MinValue;
            }
            _wasLeftButtonDown = leftDown;
            
            if (leftDown && _leftButtonDownTime != DateTime.MinValue)
            {
                double elapsed = (DateTime.Now - _leftButtonDownTime).TotalMilliseconds;
                if (elapsed >= UnlockYDelay)
                {
                    shouldLockY = false;
                }
            }
        }
        
        // 过滤启用的类别并按优先级排序（根据按键过滤，持续模式不过滤）
        var filteredDetections = detections
            .Where(d => {
                var cfg = _config.GetClassConfig(d.ClassId);
                if (cfg == null) return true; // 没有配置的类别默认启用
                if (!cfg.Enabled) return false; // 类别被禁用
                
                // 持续模式不按按键过滤
                if (isContinuousAimMode || isContinuousTriggerMode) return true;
                
                // 根据当前按键过滤
                if (isTriggerMode && !cfg.EnableForTrigger) return false;
                if (isButton1Pressed && !cfg.EnableForButton1) return false;
                if (isButton2Pressed && !cfg.EnableForButton2) return false;
                
                return true;
            })
            .OrderByDescending(d => {
                var cfg = _config.GetClassConfig(d.ClassId);
                return cfg?.Priority ?? 0;
            })
            .ToList();
        
        if (filteredDetections.Count == 0)
        {
            _lockedTarget = null;
            return;
        }
        
        // 选择最佳目标（带粘性机制）
        var bestDetection = SelectBestTargetWithStickiness(filteredDetections, frameWidth, frameHeight);
        if (bestDetection == null) return;
        
        // 获取该类别的配置
        var classConfig = _config.GetClassConfig(bestDetection.ClassId);
        
        // 确定当前按键类型 (1=触发按键1, 2=触发按键2, 3=扳机)
        // 持续模式下默认使用触发按键1的设置
        int currentButtonType = 0;
        if (isTriggerButtonPressed || isContinuousTriggerMode) currentButtonType = 3;
        else if (isButton1Pressed || isContinuousAimMode) currentButtonType = 1;
        else if (isButton2Pressed) currentButtonType = 2;
        
        // 获取 Y 轴偏移（支持按键独立设置）
        float location;
        if (classConfig != null && currentButtonType > 0)
        {
            location = classConfig.GetLocationForButton(currentButtonType);
        }
        else
        {
            location = classConfig?.Location ?? _config.Location;
        }
        
        // 转换数据格式
        var (boxes, indices, classes) = DetectionConverter.Convert(new[] { bestDetection });
        var point = DetectionConverter.BuildScreenPoint(frameWidth, frameHeight);
        
        // 持续扳机模式：只开枪不自瞄
        if (isContinuousTriggerMode && !isContinuousAimMode && !isAimMode && !isTriggerMode)
        {
            // 只处理扳机逻辑，不进行自瞄
            if (_device != null)
            {
                CheckAndFireTriggerWithClass(boxes, indices, point, classConfig);
            }
            return;
        }
        
        // 需要自瞄的情况：持续自瞄模式、按键自瞄模式、扳机模式
        bool shouldAim = isContinuousAimMode || isAimMode || isTriggerMode;
        
        if (shouldAim)
        {
            // 确定当前激活的按键ID（用于独立参数）
            // 持续模式使用统一参数
            int activeButtonId = 0;
            if (!UseUnifiedParams && !isContinuousAimMode)
            {
                if (isTriggerMode) activeButtonId = 6;
                else if (isButton1Pressed) activeButtonId = AimButton;
                else if (isButton2Pressed) activeButtonId = AimButton2;
            }
            
            // 保存原始参数
            ButtonAimParams? originalParams = null;
            if (activeButtonId > 0)
            {
                originalParams = new ButtonAimParams();
                originalParams.CopyFrom(_config);
                var buttonParams = _config.GetButtonParams(activeButtonId);
                buttonParams.ApplyTo(_config);
            }
            
            // 临时修改配置中的Location
            float originalLocation = _config.Location;
            _config.Location = location;
            
            // 调用 AimPipeline 处理
            _pipeline.Process(boxes, indices, classes, point, _config, false, shouldLockY);
            
            // 恢复原始Location
            _config.Location = originalLocation;
            
            // 恢复原始参数
            if (originalParams != null)
            {
                originalParams.ApplyTo(_config);
            }
        }
        
        // 扳机逻辑（按键扳机或持续扳机）
        if ((isTriggerMode || isContinuousTriggerMode) && _device != null)
        {
            CheckAndFireTriggerWithClass(boxes, indices, point, classConfig);
        }
    }
    
    /// <summary>
    /// 选择最佳目标（带粘性机制，避免多目标抽搐）
    /// </summary>
    private Detection? SelectBestTargetWithStickiness(List<Detection> detections, int frameWidth, int frameHeight)
    {
        if (detections.Count == 0)
        {
            _lockedTarget = null;
            return null;
        }
        
        float centerX = frameWidth / 2f;
        float centerY = frameHeight / 2f;
        
        var highestPriority = detections.Max(d => _config.GetClassConfig(d.ClassId)?.Priority ?? 0);
        var topPriorityTargets = detections.Where(d => (_config.GetClassConfig(d.ClassId)?.Priority ?? 0) == highestPriority).ToList();
        
        var targetsWithDist = topPriorityTargets.Select(d => {
            float dx = d.X - centerX;
            float dy = d.Y - centerY;
            return (det: d, dist: (float)Math.Sqrt(dx * dx + dy * dy));
        }).OrderBy(x => x.dist).ToList();
        
        if (targetsWithDist.Count == 0)
        {
            _lockedTarget = null;
            return null;
        }
        
        var nearest = targetsWithDist[0];
        
        if (_lockedTarget == null)
        {
            _lockedTarget = nearest.det;
            _lockedTargetDist = nearest.dist;
            return nearest.det;
        }
        
        var lockedStillExists = targetsWithDist.FirstOrDefault(x => 
            Math.Abs(x.det.X - _lockedTarget.X) < 50 && 
            Math.Abs(x.det.Y - _lockedTarget.Y) < 50 &&
            x.det.ClassId == _lockedTarget.ClassId);
        
        if (lockedStillExists.det != null)
        {
            _lockedTarget = lockedStillExists.det;
            _lockedTargetDist = lockedStillExists.dist;
            
            if (TargetStickiness > 0 && nearest.det != lockedStillExists.det)
            {
                float stickyThreshold = _lockedTargetDist * (1 - TargetStickiness / 100f);
                if (nearest.dist < stickyThreshold)
                {
                    _lockedTarget = nearest.det;
                    _lockedTargetDist = nearest.dist;
                    return nearest.det;
                }
            }
            
            return _lockedTarget;
        }
        else
        {
            _lockedTarget = nearest.det;
            _lockedTargetDist = nearest.dist;
            return nearest.det;
        }
    }
    
    /// <summary>
    /// 选择最佳目标（优先级最高且距离最近）- 保留旧方法备用
    /// </summary>
    private Detection? SelectBestTarget(List<Detection> detections, int frameWidth, int frameHeight)
    {
        if (detections.Count == 0) return null;
        
        float centerX = frameWidth / 2f;
        float centerY = frameHeight / 2f;
        
        var grouped = detections.GroupBy(d => _config.GetClassConfig(d.ClassId)?.Priority ?? 0)
            .OrderByDescending(g => g.Key)
            .First();
        
        return grouped.OrderBy(d => {
            float dx = d.X - centerX;
            float dy = d.Y - centerY;
            return dx * dx + dy * dy;
        }).First();
    }
}
