using System.Collections.ObjectModel;
using System.IO;

namespace VTXPlugin;

/// <summary>
/// 配置文件列表与加载/保存
/// </summary>
public partial class VTXPlugin
{
    public ObservableCollection<string> ConfigFiles { get; } = new();
    public string CurrentConfigName { get => _currentConfigName; set { _currentConfigName = value; OnPropertyChanged(); } }

    public void SaveConfig() => SaveConfigAs(_currentConfigName);

    public void SaveConfigAs(string name)
    {
        try
        {
            Directory.CreateDirectory(ConfigDir);
            _config.Save(GetConfigPath(name));
            _currentConfigName = name;
            RefreshConfigFiles();
            _host?.ShowStatus($"配置已保存: {name}");
        }
        catch (Exception ex) { _host?.ShowStatus($"保存失败: {ex.Message}"); }
    }

    public void LoadConfigByName(string name)
    {
        try
        {
            var loaded = VTXLib.AimConfig.Load(GetConfigPath(name));
            _config = loaded;
            _currentConfigName = name;
            _pipeline?.Reset();
            ClampAimButtonIndices();
            NotifyAllConfigProperties();
            _host?.ShowStatus($"配置已加载: {name}");
        }
        catch (Exception ex) { _host?.ShowStatus($"加载失败: {ex.Message}"); }
    }

    public void DeleteConfig(string name)
    {
        if (name == "default") { _host?.ShowStatus("无法删除默认配置"); return; }
        try
        {
            var path = GetConfigPath(name);
            if (File.Exists(path)) File.Delete(path);
            RefreshConfigFiles();
            if (_currentConfigName == name) LoadConfigByName("default");
            _host?.ShowStatus($"配置已删除: {name}");
        }
        catch (Exception ex) { _host?.ShowStatus($"删除失败: {ex.Message}"); }
    }

    public void RefreshConfigFiles()
    {
        ConfigFiles.Clear();
        try
        {
            Directory.CreateDirectory(ConfigDir);
            foreach (var f in Directory.GetFiles(ConfigDir, "*.json"))
                ConfigFiles.Add(Path.GetFileNameWithoutExtension(f));
        }
        catch { }
        if (ConfigFiles.Count == 0) ConfigFiles.Add("default");
        OnPropertyChanged(nameof(CurrentConfigName));
    }

    private void NotifyAllConfigProperties()
    {
        OnPropertyChanged(nameof(AimKey));
        OnPropertyChanged(nameof(ShowFov));
        OnPropertyChanged(nameof(PidEnabled));
        OnPropertyChanged(nameof(P_X)); OnPropertyChanged(nameof(I_X)); OnPropertyChanged(nameof(D_X));
        OnPropertyChanged(nameof(P_Y)); OnPropertyChanged(nameof(I_Y)); OnPropertyChanged(nameof(D_Y));
        OnPropertyChanged(nameof(AdaptiveStrength)); OnPropertyChanged(nameof(VelocityGain));
        OnPropertyChanged(nameof(MaxPixels)); OnPropertyChanged(nameof(AimRangePercent));
        OnPropertyChanged(nameof(TargetStickiness));
        OnPropertyChanged(nameof(LockOnEnabled)); OnPropertyChanged(nameof(LockOnDistance)); OnPropertyChanged(nameof(LockOnMultiplier));
        OnPropertyChanged(nameof(DebounceEnabled)); OnPropertyChanged(nameof(DebounceSize));
        OnPropertyChanged(nameof(SubPixelEnabled));
        OnPropertyChanged(nameof(KalmanTrackEnabled)); OnPropertyChanged(nameof(KalmanMaxLostFrames)); OnPropertyChanged(nameof(KalmanMinHits));
        OnPropertyChanged(nameof(KalmanMatchThresholdPx)); OnPropertyChanged(nameof(KalmanVelocityLeadFrames));
        OnPropertyChanged(nameof(KalmanProcessNoiseQ)); OnPropertyChanged(nameof(KalmanMeasurementNoiseR));
        OnPropertyChanged(nameof(Location));
        OnPropertyChanged(nameof(SelectedDeviceType));
        OnPropertyChanged(nameof(SelectedComPort));
        OnPropertyChanged(nameof(NetIP)); OnPropertyChanged(nameof(NetPort)); OnPropertyChanged(nameof(NetUUID));
        OnPropertyChanged(nameof(DhzIP)); OnPropertyChanged(nameof(DhzPort));
        OnPropertyChanged(nameof(DhzRandom));
        OnPropertyChanged(nameof(BaudRate));
        OnPropertyChanged(nameof(MakcuUpgrade4MBaud));
        OnPropertyChanged(nameof(ManualModeEnabled));
        OnPropertyChanged(nameof(ManualContinuousAim));
        OnPropertyChanged(nameof(ManualContinuousTrigger));
        OnPropertyChanged(nameof(ManualRequireCrosshairHit));
        OnPropertyChanged(nameof(ManualRecoil));
        OnPropertyChanged(nameof(UseUnifiedParams));
        OnPropertyChanged(nameof(UseUnifiedTriggerParams));
        OnPropertyChanged(nameof(UseUnifiedMacroParams));
        OnPropertyChanged(nameof(UseUnifiedRecoilParams));
        OnPropertyChanged(nameof(AimButton2)); OnPropertyChanged(nameof(AimButton3)); OnPropertyChanged(nameof(AimButton4)); OnPropertyChanged(nameof(AimButton5));
        OnPropertyChanged(nameof(AimMultiKeyPriorityMode)); OnPropertyChanged(nameof(AimUseUnifiedParams));
        OnPropertyChanged(nameof(ShowCrosshair)); OnPropertyChanged(nameof(DynamicRangeEnabled));
        OnPropertyChanged(nameof(DynamicRangeMaxXPercent)); OnPropertyChanged(nameof(DynamicRangeMaxYPercent));
        OnPropertyChanged(nameof(DynamicRangeMinXPercent)); OnPropertyChanged(nameof(DynamicRangeMinYPercent)); OnPropertyChanged(nameof(DynamicRangeRecoverDelayMs));
        OnPropertyChanged(nameof(StatusJitterMaxMs)); OnPropertyChanged(nameof(OneStepOnly)); OnPropertyChanged(nameof(PidAlgorithm));
        OnPropertyChanged(nameof(MouseDeadzoneUnified)); OnPropertyChanged(nameof(MouseDeadzoneEnabled)); OnPropertyChanged(nameof(MouseDeadzoneMode));
        OnPropertyChanged(nameof(MouseDeadzoneRangePercent)); OnPropertyChanged(nameof(MouseDeadzoneTimeDelayMs));
        OnPropertyChanged(nameof(PlanktonTrackEnabled)); OnPropertyChanged(nameof(PlanktonSwitchCooldownMs)); OnPropertyChanged(nameof(PlanktonSwitchLeadPercent));
        OnPropertyChanged(nameof(PlanktonPreferNearest)); OnPropertyChanged(nameof(PlanktonMaxMissFrames)); OnPropertyChanged(nameof(PlanktonKeepLockedMiss));
        OnPropertyChanged(nameof(PlanktonMinIou)); OnPropertyChanged(nameof(PlanktonMaxNormDist));
        OnPropertyChanged(nameof(RecoilEnabled)); OnPropertyChanged(nameof(RecoilUseFirearmFile)); OnPropertyChanged(nameof(RecoilFirearmFile));
        OnPropertyChanged(nameof(RecoilTotalLengthPx)); OnPropertyChanged(nameof(RecoilDelayMs)); OnPropertyChanged(nameof(RecoilStrengthPxPerFrame)); OnPropertyChanged(nameof(RecoilOnlyWhenTargetLocked));
        OnPropertyChanged(nameof(TriggerUnifiedParams)); OnPropertyChanged(nameof(TriggerEnabled)); OnPropertyChanged(nameof(TriggerRangePercent)); OnPropertyChanged(nameof(TriggerCooldownMs));
        OnPropertyChanged(nameof(FeatureMultiEnabled)); OnPropertyChanged(nameof(FeatureDodgeEnabled)); OnPropertyChanged(nameof(FeatureEspEnabled));
    }
}
