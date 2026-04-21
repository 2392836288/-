using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows;
using AimbotLib;
using AimbotLib.Models;
using VortexVisual.Models;
using VortexVisual.Services;

namespace DeviceControlPlugin;

/// <summary>
/// 设备控制插件 - 核心类（partial class 入口）
/// </summary>
public partial class DeviceControlPlugin : IYoloPlugin, INotifyPropertyChanged
{
    public string Name => "设备控制";
    public string Description => "连接硬件设备进行控制";
    public string Version => "4.6";
    public string Author => "Hurricane";

    private IPluginHost? _host;
    private bool _isEnabled;
    private DeviceController? _device;
    private FrameworkElement? _settingsView;
    
    // AimbotLib 集成
    private AimPipeline? _pipeline;
    private AimConfig _config = new();
    private static readonly string ConfigFolder = System.IO.Path.Combine(
        System.IO.Path.GetDirectoryName(typeof(DeviceControlPlugin).Assembly.Location) ?? "", "config");
    private static readonly string ScriptsFolder = System.IO.Path.Combine(
        System.IO.Path.GetDirectoryName(typeof(DeviceControlPlugin).Assembly.Location) ?? "", "scripts");
    private string _currentConfigName = "default";
    private string _currentModelName = "";
    private List<string> _configFiles = new();
    private System.Collections.ObjectModel.ObservableCollection<string> _configFilesObservable = new();
    
    // 模型类别信息
    private List<string> _classNames = new();
    private System.Collections.ObjectModel.ObservableCollection<string> _classNamesForDisplay = new();
    
    // 类别管理UI
    private int _selectedClassIndex = -1;
    
    public List<string> ClassNames => _classNames;
    public System.Collections.ObjectModel.ObservableCollection<string> ClassNamesForDisplay => _classNamesForDisplay;
    
    /// <summary>
    /// 刷新类别显示列表
    /// </summary>
    private void RefreshClassNamesForDisplay()
    {
        _classNamesForDisplay.Clear();
        for (int i = 0; i < _classNames.Count; i++)
        {
            _classNamesForDisplay.Add($"[{i}] {_classNames[i]}");
        }
        OnPropertyChanged(nameof(ClassNamesForDisplay));
        
        // 自动选择第一个类别
        if (_classNames.Count > 0 && _selectedClassIndex < 0)
        {
            SelectedClassIndex = 0;
        }
    }
    public int SelectedClassIndex 
    { 
        get => _selectedClassIndex; 
        set 
        { 
            _selectedClassIndex = value; 
            OnPropertyChanged();
            OnPropertyChanged(nameof(SelectedClassConfig));
            OnPropertyChanged(nameof(SelectedClassEnabled));
            OnPropertyChanged(nameof(SelectedClassPriority));
            OnPropertyChanged(nameof(SelectedClassLocation));
            OnPropertyChanged(nameof(SelectedClassTriggerX));
            OnPropertyChanged(nameof(SelectedClassTriggerY));
            OnPropertyChanged(nameof(SelectedClassEnableForButton1));
            OnPropertyChanged(nameof(SelectedClassEnableForButton2));
            OnPropertyChanged(nameof(SelectedClassEnableForTrigger));
            OnPropertyChanged(nameof(SelectedClassUseButtonLocations));
            OnPropertyChanged(nameof(SelectedClassLocationButton1));
            OnPropertyChanged(nameof(SelectedClassLocationButton2));
            OnPropertyChanged(nameof(SelectedClassLocationTrigger));
        } 
    }
    
    public ClassConfig? SelectedClassConfig => _selectedClassIndex >= 0 ? _config.GetClassConfig(_selectedClassIndex) : null;
    
    public bool SelectedClassEnabled
    {
        get => SelectedClassConfig?.Enabled ?? true;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.Enabled = value; OnPropertyChanged(); } }
    }
    
    public int SelectedClassPriority
    {
        get => SelectedClassConfig?.Priority ?? 0;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.Priority = Math.Clamp(value, 0, 10); OnPropertyChanged(); } }
    }
    
    public float SelectedClassLocation
    {
        get => SelectedClassConfig?.Location ?? 0.5f;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.Location = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    }
    
    // 按键独立Y轴偏移
    public bool SelectedClassUseButtonLocations
    {
        get => SelectedClassConfig?.UseButtonLocations ?? false;
        set 
        { 
            if (SelectedClassConfig != null) 
            { 
                SelectedClassConfig.UseButtonLocations = value;
                if (value) SelectedClassConfig.EnsureButtonLocations();
                OnPropertyChanged();
                OnPropertyChanged(nameof(SelectedClassLocationButton1));
                OnPropertyChanged(nameof(SelectedClassLocationButton2));
                OnPropertyChanged(nameof(SelectedClassLocationTrigger));
            } 
        }
    }
    
    public float SelectedClassLocationButton1
    {
        get => SelectedClassConfig?.GetLocationForButton(1) ?? 0.5f;
        set 
        { 
            if (SelectedClassConfig != null) 
            { 
                SelectedClassConfig.EnsureButtonLocations();
                SelectedClassConfig.SetLocationForButton(1, Math.Clamp(value, 0f, 1f)); 
                OnPropertyChanged(); 
            } 
        }
    }
    
    public float SelectedClassLocationButton2
    {
        get => SelectedClassConfig?.GetLocationForButton(2) ?? 0.5f;
        set 
        { 
            if (SelectedClassConfig != null) 
            { 
                SelectedClassConfig.EnsureButtonLocations();
                SelectedClassConfig.SetLocationForButton(2, Math.Clamp(value, 0f, 1f)); 
                OnPropertyChanged(); 
            } 
        }
    }
    
    public float SelectedClassLocationTrigger
    {
        get => SelectedClassConfig?.GetLocationForButton(3) ?? 0.5f;
        set 
        { 
            if (SelectedClassConfig != null) 
            { 
                SelectedClassConfig.EnsureButtonLocations();
                SelectedClassConfig.SetLocationForButton(3, Math.Clamp(value, 0f, 1f)); 
                OnPropertyChanged(); 
            } 
        }
    }
    
    public float SelectedClassTriggerX
    {
        get => SelectedClassConfig?.TriggerThresholdX ?? 0.1f;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.TriggerThresholdX = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    }
    
    public float SelectedClassTriggerY
    {
        get => SelectedClassConfig?.TriggerThresholdY ?? 0.1f;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.TriggerThresholdY = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    }
    
    public bool SelectedClassEnableForButton1
    {
        get => SelectedClassConfig?.EnableForButton1 ?? true;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.EnableForButton1 = value; OnPropertyChanged(); } }
    }
    
    public bool SelectedClassEnableForButton2
    {
        get => SelectedClassConfig?.EnableForButton2 ?? true;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.EnableForButton2 = value; OnPropertyChanged(); } }
    }
    
    public bool SelectedClassEnableForTrigger
    {
        get => SelectedClassConfig?.EnableForTrigger ?? true;
        set { if (SelectedClassConfig != null) { SelectedClassConfig.EnableForTrigger = value; OnPropertyChanged(); } }
    }
    
    // 独立参数 - 按触发按键1/2/扳机
    public string[] ParamButtonNames { get; } = { "触发按键1", "触发按键2", "扳机按键" };
    private int _selectedParamButtonIndex = 0;
    
    public int SelectedParamButtonIndex
    {
        get => _selectedParamButtonIndex;
        set
        {
            _selectedParamButtonIndex = value;
            OnPropertyChanged();
            NotifyParamButtonProperties();
        }
    }
    
    private ButtonAimParams? GetSelectedButtonParams()
    {
        int buttonId = _selectedParamButtonIndex switch
        {
            0 => AimButton > 0 ? AimButton : 1,  // 触发按键1
            1 => AimButton2 > 0 ? AimButton2 : 2, // 触发按键2
            2 => 6, // 扳机固定为6
            _ => 1
        };
        return _config.GetButtonParams(buttonId);
    }
    
    private void NotifyParamButtonProperties()
    {
        OnPropertyChanged(nameof(ParamPidEnabled));
        OnPropertyChanged(nameof(ParamP_X));
        OnPropertyChanged(nameof(ParamI_X));
        OnPropertyChanged(nameof(ParamD_X));
        OnPropertyChanged(nameof(ParamP_Y));
        OnPropertyChanged(nameof(ParamI_Y));
        OnPropertyChanged(nameof(ParamD_Y));
        OnPropertyChanged(nameof(ParamAdaptiveStrength));
        OnPropertyChanged(nameof(ParamVelocityGain));
        OnPropertyChanged(nameof(ParamMaxPixels));
        OnPropertyChanged(nameof(ParamEffectiveRangePercent));
        OnPropertyChanged(nameof(ParamTargetStickiness));
        OnPropertyChanged(nameof(ParamLocation));
        OnPropertyChanged(nameof(ParamSubPixelEnabled));
        OnPropertyChanged(nameof(ParamDebounceEnabled));
        OnPropertyChanged(nameof(ParamDebounceSize));
        OnPropertyChanged(nameof(ParamLockOnEnabled));
        OnPropertyChanged(nameof(ParamLockOnDistance));
        OnPropertyChanged(nameof(ParamLockOnMultiplier));
    }
    
    /// <summary>
    /// 通知类别配置相关属性更新
    /// </summary>
    private void NotifyClassConfigProperties()
    {
        OnPropertyChanged(nameof(SelectedClassConfig));
        OnPropertyChanged(nameof(SelectedClassEnabled));
        OnPropertyChanged(nameof(SelectedClassPriority));
        OnPropertyChanged(nameof(SelectedClassLocation));
        OnPropertyChanged(nameof(SelectedClassUseButtonLocations));
        OnPropertyChanged(nameof(SelectedClassLocationButton1));
        OnPropertyChanged(nameof(SelectedClassLocationButton2));
        OnPropertyChanged(nameof(SelectedClassLocationTrigger));
        OnPropertyChanged(nameof(SelectedClassTriggerX));
        OnPropertyChanged(nameof(SelectedClassTriggerY));
        OnPropertyChanged(nameof(SelectedClassEnableForButton1));
        OnPropertyChanged(nameof(SelectedClassEnableForButton2));
        OnPropertyChanged(nameof(SelectedClassEnableForTrigger));
    }
    
    // 独立参数属性
    public bool ParamPidEnabled { get => GetSelectedButtonParams()?.PidEnabled ?? true; set { var p = GetSelectedButtonParams(); if (p != null) { p.PidEnabled = value; OnPropertyChanged(); } } }
    public float ParamP_X { get => GetSelectedButtonParams()?.P_X ?? 0.3f; set { var p = GetSelectedButtonParams(); if (p != null) { p.P_X = value; OnPropertyChanged(); } } }
    public float ParamI_X { get => GetSelectedButtonParams()?.I_X ?? 0.1f; set { var p = GetSelectedButtonParams(); if (p != null) { p.I_X = value; OnPropertyChanged(); } } }
    public float ParamD_X { get => GetSelectedButtonParams()?.D_X ?? 0.1f; set { var p = GetSelectedButtonParams(); if (p != null) { p.D_X = value; OnPropertyChanged(); } } }
    public float ParamP_Y { get => GetSelectedButtonParams()?.P_Y ?? 0.3f; set { var p = GetSelectedButtonParams(); if (p != null) { p.P_Y = value; OnPropertyChanged(); } } }
    public float ParamI_Y { get => GetSelectedButtonParams()?.I_Y ?? 0.1f; set { var p = GetSelectedButtonParams(); if (p != null) { p.I_Y = value; OnPropertyChanged(); } } }
    public float ParamD_Y { get => GetSelectedButtonParams()?.D_Y ?? 0.1f; set { var p = GetSelectedButtonParams(); if (p != null) { p.D_Y = value; OnPropertyChanged(); } } }
    public float ParamAdaptiveStrength { get => GetSelectedButtonParams()?.AdaptiveStrength ?? 0.5f; set { var p = GetSelectedButtonParams(); if (p != null) { p.AdaptiveStrength = value; OnPropertyChanged(); } } }
    public float ParamVelocityGain { get => GetSelectedButtonParams()?.VelocityGain ?? 0.3f; set { var p = GetSelectedButtonParams(); if (p != null) { p.VelocityGain = value; OnPropertyChanged(); } } }
    public int ParamMaxPixels { get => GetSelectedButtonParams()?.MaxPixels ?? 15; set { var p = GetSelectedButtonParams(); if (p != null) { p.MaxPixels = value; OnPropertyChanged(); } } }
    public int ParamEffectiveRangePercent { get => GetSelectedButtonParams()?.EffectiveRangePercent ?? 50; set { var p = GetSelectedButtonParams(); if (p != null) { p.EffectiveRangePercent = value; OnPropertyChanged(); } } }
    public int ParamTargetStickiness { get => GetSelectedButtonParams()?.TargetStickiness ?? 30; set { var p = GetSelectedButtonParams(); if (p != null) { p.TargetStickiness = value; OnPropertyChanged(); } } }
    public float ParamLocation { get => GetSelectedButtonParams()?.Location ?? 0.75f; set { var p = GetSelectedButtonParams(); if (p != null) { p.Location = value; OnPropertyChanged(); } } }
    public bool ParamSubPixelEnabled { get => GetSelectedButtonParams()?.SubPixelEnabled ?? true; set { var p = GetSelectedButtonParams(); if (p != null) { p.SubPixelEnabled = value; OnPropertyChanged(); } } }
    public bool ParamDebounceEnabled { get => GetSelectedButtonParams()?.DebounceEnabled ?? false; set { var p = GetSelectedButtonParams(); if (p != null) { p.DebounceEnabled = value; OnPropertyChanged(); } } }
    public int ParamDebounceSize { get => GetSelectedButtonParams()?.DebounceSize ?? 3; set { var p = GetSelectedButtonParams(); if (p != null) { p.DebounceSize = value; OnPropertyChanged(); } } }
    public bool ParamLockOnEnabled { get => GetSelectedButtonParams()?.LockOnEnabled ?? false; set { var p = GetSelectedButtonParams(); if (p != null) { p.LockOnEnabled = value; OnPropertyChanged(); } } }
    public int ParamLockOnDistance { get => GetSelectedButtonParams()?.LockOnDistance ?? 10; set { var p = GetSelectedButtonParams(); if (p != null) { p.LockOnDistance = value; OnPropertyChanged(); } } }
    public float ParamLockOnMultiplier { get => GetSelectedButtonParams()?.LockOnMultiplier ?? 3f; set { var p = GetSelectedButtonParams(); if (p != null) { p.LockOnMultiplier = value; OnPropertyChanged(); } } }
    
    public bool IsEnabled { get => _isEnabled; set => _isEnabled = value; }
    
    // 配置文件
    public string CurrentConfigName { get => _currentConfigName; set { _currentConfigName = value; OnPropertyChanged(); } }
    public System.Collections.ObjectModel.ObservableCollection<string> ConfigFiles => _configFilesObservable;
    
    public event PropertyChangedEventHandler? PropertyChanged;
    
    public void Initialize(IPluginHost host)
    {
        _host = host;
        
        // 首先检查版本
        StartHeartbeat();
        
        _device = new DeviceController();
        _pipeline = new AimPipeline(_device);
        
        // 确保配置文件夹和默认配置存在
        EnsureDefaultConfig();
        EnsureScriptsFolder();
        RefreshConfigFiles();
        RefreshLuaScripts();
        
        // 加载默认配置
        _currentConfigName = LoadDefaultConfigName();
        LoadConfig();
        
        // 初始化按键独立参数
        _config.InitButtonParams();
        
        // 加载设备配置
        LoadDeviceConfig();
        RefreshComPorts();
        
        // 初始化类别配置（使用默认模型名称）
        if (host.AllClassNames != null && host.AllClassNames.Count > 0)
        {
            _classNames = host.AllClassNames.ToList();
            _currentModelName = "default";
            _config.InitClassConfigs(_currentModelName, host.AllClassNames);
            RefreshClassNamesForDisplay();
        }
        
        // 初始化 DEL 键监听
        _keyboardHook = new GlobalKeyboardHook();
        _keyboardHook.OnDeleteKeyPressed += OnDeleteKeyPressed;
        _keyboardHook.Start();
        
        // 初始化 Lua 压枪引擎
        InitializeLuaEngine();
    }
    
    private void OnDeleteKeyPressed()
    {
        _host?.InvokeOnUI(() =>
        {
            if (IsConnected || IsSendInput)
            {
                ToggleAim();
            }
        });
    }
    
    public void Start()
    {
        // 如果心跳已停止（版本验证失败后），重新启动心跳
        if (_heartbeatTimer == null)
        {
            StartHeartbeat();
        }
        
        _host?.ShowStatus($"{Name} 已启动");
    }
    
    public void Stop()
    {
        AimEnabled = false;
        Disconnect();
        _pipeline?.Reset();
    }
    
    /// <summary>
    /// 模型切换时调用
    /// </summary>
    public void OnModelLoaded(string modelName, int classCount, IReadOnlyList<string> classNames)
    {
        _classNames = classNames.ToList();
        _currentModelName = modelName;
        _config.InitClassConfigs(modelName, classNames);
        
        // 刷新UI显示
        _host?.InvokeOnUI(() =>
        {
            RefreshClassNamesForDisplay();
            OnPropertyChanged(nameof(FlashClassName));
            // 重置选中索引以刷新类别配置UI
            if (_selectedClassIndex >= _classNames.Count)
                SelectedClassIndex = _classNames.Count > 0 ? 0 : -1;
            else
                OnPropertyChanged(nameof(SelectedClassIndex));
        });
        
        _host?.ShowStatus($"模型已加载: {modelName}, {classCount} 个类别");
    }
    
    public void Dispose()
    {
        StopHeartbeat();
        AimEnabled = false;
        Disconnect();
        _pipeline?.Reset();
        _keyboardHook?.Dispose();
        CloseSettingsWindow();
    }
    
    protected void OnPropertyChanged([CallerMemberName] string? name = null) 
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}
