using System.IO;
using AimbotLib;

namespace DeviceControlPlugin;

/// <summary>
/// 设备控制插件 - 配置管理
/// </summary>
public partial class DeviceControlPlugin
{
    private string GetConfigPath(string name) => System.IO.Path.Combine(ConfigFolder, $"{name}.json");
    private string GetDefaultLoadPath() => System.IO.Path.Combine(ConfigFolder, "DefaultLoad.ini");
    
    /// <summary>
    /// 默认加载的配置名称
    /// </summary>
    public string DefaultLoadConfigName
    {
        get => LoadDefaultConfigName();
        set { SaveDefaultConfigName(value); OnPropertyChanged(); }
    }
    
    private void EnsureDefaultConfig()
    {
        try
        {
            if (!Directory.Exists(ConfigFolder)) Directory.CreateDirectory(ConfigFolder);
            var defaultPath = GetConfigPath("default");
            if (!File.Exists(defaultPath))
            {
                new AimConfig().SaveToFile(defaultPath);
            }
        }
        catch { }
    }
    
    private void EnsureScriptsFolder()
    {
        try
        {
            if (!Directory.Exists(ScriptsFolder)) Directory.CreateDirectory(ScriptsFolder);
        }
        catch { }
    }
    
    private string LoadDefaultConfigName()
    {
        try
        {
            var path = GetDefaultLoadPath();
            if (File.Exists(path))
            {
                var name = File.ReadAllText(path).Trim();
                if (!string.IsNullOrEmpty(name) && File.Exists(GetConfigPath(name)))
                    return name;
            }
        }
        catch { }
        return "default";
    }
    
    private void SaveDefaultConfigName(string name)
    {
        try
        {
            File.WriteAllText(GetDefaultLoadPath(), name);
        }
        catch { }
    }
    
    public void DeleteConfig(string name)
    {
        if (name == "default") { _host?.ShowStatus("无法删除默认配置"); return; }
        try
        {
            var path = GetConfigPath(name);
            if (File.Exists(path))
            {
                File.Delete(path);
                RefreshConfigFiles();
                if (_currentConfigName == name)
                {
                    _currentConfigName = "default";
                    LoadConfig();
                }
                _host?.ShowStatus($"配置已删除: {name}");
                RebuildConfigListUI();
            }
        }
        catch (Exception ex) { _host?.ShowStatus($"删除失败: {ex.Message}"); }
    }
    
    public void SaveConfig() => SaveConfigAs(_currentConfigName);
    
    public void SaveConfigAs(string name)
    {
        try
        {
            if (!Directory.Exists(ConfigFolder)) Directory.CreateDirectory(ConfigFolder);
            
            if (!string.IsNullOrEmpty(_currentModelName) && _classNames.Count > 0)
            {
                _config.CurrentModelName = _currentModelName;
                if (!_config.ModelClassConfigs.ContainsKey(_currentModelName))
                {
                    _config.InitClassConfigs(_currentModelName, _classNames);
                }
            }
            
            _config.SaveToFile(GetConfigPath(name));
            _currentConfigName = name;
            RefreshConfigFiles();
            _host?.ShowStatus($"配置已保存: {name}");
        }
        catch (Exception ex)
        {
            _host?.ShowStatus($"保存配置失败: {ex.Message}");
        }
    }
    
    public void LoadConfig() => LoadConfigByName(_currentConfigName);
    
    public void LoadConfigByName(string name)
    {
        try
        {
            var path = GetConfigPath(name);
            if (!File.Exists(path))
            {
                var oldPath = System.IO.Path.Combine(System.IO.Path.GetDirectoryName(ConfigFolder) ?? "", "aim_config.json");
                if (File.Exists(oldPath)) path = oldPath;
            }
            
            var loaded = AimConfig.LoadFromFile(path);
            if (loaded != null)
            {
                _config = loaded;
                _config.CurrentModelName = _currentModelName;
                _config.InitButtonParams(); // 确保按键参数已初始化
                
                // 如果有类别，确保类别配置已初始化
                if (_classNames.Count > 0)
                {
                    _config.InitClassConfigs(_currentModelName, _classNames);
                }
                
                _currentConfigName = name;
                NotifyAllConfigProperties();
                NotifyParamButtonProperties(); // 通知独立参数属性更新
                
                // 重置类别选择索引以刷新UI绑定
                var currentIndex = _selectedClassIndex;
                if (_classNames.Count > 0)
                {
                    // 强制触发属性更新：先设为-1再恢复
                    _selectedClassIndex = -1;
                    OnPropertyChanged(nameof(SelectedClassIndex));
                    SelectedClassIndex = currentIndex >= 0 && currentIndex < _classNames.Count ? currentIndex : 0;
                }
                else
                {
                    NotifyClassConfigProperties(); // 无类别时仅通知属性更新
                }
                
                _host?.ShowStatus($"配置已加载: {name}");
            }
        }
        catch (Exception ex)
        {
            _host?.ShowStatus($"加载配置失败: {ex.Message}");
        }
    }
    
    public void RefreshConfigFiles()
    {
        // 保存当前选择
        var currentName = _currentConfigName;
        var defaultName = LoadDefaultConfigName();
        
        _configFilesObservable.Clear();
        try
        {
            if (!Directory.Exists(ConfigFolder)) Directory.CreateDirectory(ConfigFolder);
            foreach (var file in Directory.GetFiles(ConfigFolder, "*.json"))
            {
                _configFilesObservable.Add(System.IO.Path.GetFileNameWithoutExtension(file));
            }
            if (_configFilesObservable.Count == 0) _configFilesObservable.Add("default");
        }
        catch { _configFilesObservable.Add("default"); }
        
        // 恢复选择（触发属性通知以更新UI）
        OnPropertyChanged(nameof(CurrentConfigName));
        OnPropertyChanged(nameof(DefaultLoadConfigName));
    }
    
    /// <summary>
    /// 创建新配置
    /// </summary>
    public void CreateConfig(string name)
    {
        if (string.IsNullOrWhiteSpace(name))
        {
            _host?.ShowStatus("配置名称不能为空");
            return;
        }
        
        // 移除非法字符
        name = name.Trim();
        foreach (var c in System.IO.Path.GetInvalidFileNameChars())
        {
            name = name.Replace(c.ToString(), "");
        }
        
        if (string.IsNullOrEmpty(name))
        {
            _host?.ShowStatus("配置名称包含非法字符");
            return;
        }
        
        var path = GetConfigPath(name);
        if (File.Exists(path))
        {
            _host?.ShowStatus($"配置 {name} 已存在");
            return;
        }
        
        try
        {
            // 保存当前配置到新文件
            SaveConfigAs(name);
            _host?.ShowStatus($"配置已创建: {name}");
        }
        catch (Exception ex)
        {
            _host?.ShowStatus($"创建配置失败: {ex.Message}");
        }
    }
    
    private void NotifyAllConfigProperties()
    {
        OnPropertyChanged(nameof(PidEnabled));
        OnPropertyChanged(nameof(P_X)); OnPropertyChanged(nameof(I_X)); OnPropertyChanged(nameof(D_X));
        OnPropertyChanged(nameof(P_Y)); OnPropertyChanged(nameof(I_Y)); OnPropertyChanged(nameof(D_Y));
        OnPropertyChanged(nameof(AdaptiveStrength)); OnPropertyChanged(nameof(VelocityGain));
        OnPropertyChanged(nameof(MaxPixels)); OnPropertyChanged(nameof(EffectiveRangePercent)); OnPropertyChanged(nameof(TargetStickiness));
        OnPropertyChanged(nameof(LockOnEnabled)); OnPropertyChanged(nameof(LockOnDistance)); OnPropertyChanged(nameof(LockOnMultiplier));
        OnPropertyChanged(nameof(DebounceEnabled)); OnPropertyChanged(nameof(DebounceSize));
        OnPropertyChanged(nameof(SubPixelEnabled));
        OnPropertyChanged(nameof(Location));
        OnPropertyChanged(nameof(AimButton)); OnPropertyChanged(nameof(AimButton2));
        OnPropertyChanged(nameof(UseUnifiedParams)); OnPropertyChanged(nameof(UseIndependentParams));
        OnPropertyChanged(nameof(ContinuousAim)); OnPropertyChanged(nameof(ContinuousTrigger));
        OnPropertyChanged(nameof(TriggerButton)); OnPropertyChanged(nameof(TriggerInterval));
        OnPropertyChanged(nameof(TriggerThresholdX)); OnPropertyChanged(nameof(TriggerThresholdY));
        OnPropertyChanged(nameof(TriggerFirstDelay));
        OnPropertyChanged(nameof(UnlockYEnabled)); OnPropertyChanged(nameof(UnlockYDelay));
        OnPropertyChanged(nameof(RecoilEnabled)); OnPropertyChanged(nameof(RecoilMode));
        OnPropertyChanged(nameof(RecoilSpeed)); OnPropertyChanged(nameof(RecoilFirstPull));
        OnPropertyChanged(nameof(RecoilFirstDuration)); OnPropertyChanged(nameof(RecoilButton));
        OnPropertyChanged(nameof(RecoilStartDelay)); OnPropertyChanged(nameof(RecoilTriggerMode));
        OnPropertyChanged(nameof(RecoilShotInterval));
        OnPropertyChanged(nameof(IsLuaMode)); OnPropertyChanged(nameof(LuaScriptStatus));
        OnPropertyChanged(nameof(FlashEnabled)); OnPropertyChanged(nameof(FlashClassId));
        OnPropertyChanged(nameof(FlashClassName)); OnPropertyChanged(nameof(FlashDirectionMode));
        OnPropertyChanged(nameof(FlashDistance)); OnPropertyChanged(nameof(FlashAutoReturn));
        OnPropertyChanged(nameof(FlashReturnDelay)); OnPropertyChanged(nameof(FlashCooldown));
        OnPropertyChanged(nameof(CurrentConfigName));
    }
}
