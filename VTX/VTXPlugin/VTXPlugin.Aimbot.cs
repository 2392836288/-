using System.Collections.Generic;
using VortexVisual.Models;
using VTXLib;
using VTXLib.Models;

namespace VTXPlugin;

/// <summary>
/// 自瞄、找色与叠加层（WhizKid 行为模型）
/// </summary>
public partial class VTXPlugin
{
    private bool _aimEnabled;
    private CrosshairFinder? _crosshairFinder;
    private bool _crosshairFound;

    // 瞄准延迟状态
    private DateTime? _aimKeyPressTime;   // AimKey 按下时刻
    private int _currentAimDelay;         // 本次按下计算出的实际延迟（含动态随机）
    private bool _aimKeyWasDown;          // 上一帧是否按下（用于检测上升沿）
    private static readonly Random _delayRng = new();

    private const string OverlayKeyAimUi = "vtx_aim_ui";
    private float _planktonLastX, _planktonLastY, _planktonLastW, _planktonLastH;
    private int _planktonLastClassId = int.MinValue;
    private DateTime _planktonLastSwitchUtc = DateTime.MinValue;
    private bool _planktonHasLast;

    // 吸色暂存
    private bool _hasPickedColor;
    internal float _pickedH, _pickedS, _pickedV;
    private byte _pickedR, _pickedG, _pickedB;

    /// <summary>是否已吸取颜色（控制"应用到新色段"按钮可见性）</summary>
    public bool HasPickedColor { get => _hasPickedColor; private set { _hasPickedColor = value; OnPropertyChanged(); } }
    /// <summary>吸取颜色的 HSV 描述文字</summary>
    public string PickedColorHsv => _hasPickedColor ? $"H:{_pickedH:F0} S:{_pickedS:F0} V:{_pickedV:F0}" : "";
    /// <summary>吸取颜色的 RGB（用于 UI 色块预览）</summary>
    public (byte r, byte g, byte b) PickedColorRgb => (_pickedR, _pickedG, _pickedB);

    public bool AimEnabled
    {
        get => _aimEnabled;
        set
        {
            if (_aimEnabled == value) return;
            _aimEnabled = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(AimButtonText));
            if (!value)
            {
                _pipeline?.Reset();
                _host?.ClearOverlay(OverlayKeyAimUi);
            }
        }
    }

    public string AimButtonText => AimEnabled ? "关闭自瞄" : "开启自瞄";

    // 触发按键 / FOV（按键为 UI 下拉索引 0~6）
    public int AimKey { get => _config.AimKey; set { _config.AimKey = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }
    public int AimButton2 { get => _config.AimButton2; set { _config.AimButton2 = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }
    public int AimButton3 { get => _config.AimButton3; set { _config.AimButton3 = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }
    public int AimButton4 { get => _config.AimButton4; set { _config.AimButton4 = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }
    public int AimButton5 { get => _config.AimButton5; set { _config.AimButton5 = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }
    public int AimMultiKeyPriorityMode { get => _config.AimMultiKeyPriorityMode; set { _config.AimMultiKeyPriorityMode = Math.Clamp(value, 0, 2); OnPropertyChanged(); } }
    public bool AimUseUnifiedParams { get => _config.AimUseUnifiedParams; set { _config.AimUseUnifiedParams = value; OnPropertyChanged(); } }
    public bool ShowCrosshair { get => _config.ShowCrosshair; set { _config.ShowCrosshair = value; OnPropertyChanged(); } }
    public bool DynamicRangeEnabled { get => _config.DynamicRangeEnabled; set { _config.DynamicRangeEnabled = value; OnPropertyChanged(); } }
    public int DynamicRangeMaxXPercent { get => _config.DynamicRangeMaxXPercent; set { _config.DynamicRangeMaxXPercent = Math.Clamp(value, 10, 100); OnPropertyChanged(); } }
    public int DynamicRangeMaxYPercent { get => _config.DynamicRangeMaxYPercent; set { _config.DynamicRangeMaxYPercent = Math.Clamp(value, 10, 100); OnPropertyChanged(); } }
    public int DynamicRangeMinXPercent { get => _config.DynamicRangeMinXPercent; set { _config.DynamicRangeMinXPercent = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public int DynamicRangeMinYPercent { get => _config.DynamicRangeMinYPercent; set { _config.DynamicRangeMinYPercent = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public int DynamicRangeRecoverDelayMs { get => _config.DynamicRangeRecoverDelayMs; set { _config.DynamicRangeRecoverDelayMs = Math.Clamp(value, 0, 5000); OnPropertyChanged(); } }
    public int StatusJitterMaxMs { get => _config.StatusJitterMaxMs; set { _config.StatusJitterMaxMs = Math.Clamp(value, 0, 10); OnPropertyChanged(); } }
    public bool OneStepOnly { get => _config.OneStepOnly; set { _config.OneStepOnly = value; OnPropertyChanged(); } }
    public int PidAlgorithm { get => _config.PidAlgorithm; set { _config.PidAlgorithm = Math.Clamp(value, 0, 6); OnPropertyChanged(); } }

    public bool ShowFov { get => _config.ShowFov; set { _config.ShowFov = value; OnPropertyChanged(); } }
    public int AimDelay { get => _config.AimDelay; set { _config.AimDelay = Math.Clamp(value, 0, 500); OnPropertyChanged(); } }
    public bool DynamicDelayEnabled { get => _config.DynamicDelayEnabled; set { _config.DynamicDelayEnabled = value; OnPropertyChanged(); } }

    // 鼠标死区
    public bool MouseDeadzoneUnified { get => _config.MouseDeadzone.UnifiedParams; set { _config.MouseDeadzone.UnifiedParams = value; OnPropertyChanged(); } }
    public bool MouseDeadzoneEnabled { get => _config.MouseDeadzone.Enabled; set { _config.MouseDeadzone.Enabled = value; OnPropertyChanged(); } }
    public int MouseDeadzoneMode { get => _config.MouseDeadzone.Mode; set { _config.MouseDeadzone.Mode = Math.Clamp(value, 0, 1); OnPropertyChanged(); } }
    public int MouseDeadzoneRangePercent { get => _config.MouseDeadzone.RangePercent; set { _config.MouseDeadzone.RangePercent = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public int MouseDeadzoneTimeDelayMs { get => _config.MouseDeadzone.TimeDelayMs; set { _config.MouseDeadzone.TimeDelayMs = Math.Clamp(value, 0, 5000); OnPropertyChanged(); } }

    // 跟踪（Plankton）
    public bool PlanktonTrackEnabled { get => _config.PlanktonTrack.Enabled; set { _config.PlanktonTrack.Enabled = value; OnPropertyChanged(); } }
    public int PlanktonSwitchCooldownMs { get => _config.PlanktonTrack.TargetSwitchCooldownMs; set { _config.PlanktonTrack.TargetSwitchCooldownMs = Math.Clamp(value, 0, 500); OnPropertyChanged(); } }
    public int PlanktonSwitchLeadPercent { get => _config.PlanktonTrack.TargetSwitchLeadPercent; set { _config.PlanktonTrack.TargetSwitchLeadPercent = Math.Clamp(value, 0, 100); OnPropertyChanged(); } }
    public bool PlanktonPreferNearest { get => _config.PlanktonTrack.PreferNearestCrosshair; set { _config.PlanktonTrack.PreferNearestCrosshair = value; OnPropertyChanged(); } }
    public int PlanktonMaxMissFrames { get => _config.PlanktonTrack.MaxMissFrames; set { _config.PlanktonTrack.MaxMissFrames = Math.Clamp(value, 0, 60); OnPropertyChanged(); } }
    public int PlanktonKeepLockedMiss { get => _config.PlanktonTrack.KeepLockedMiss; set { _config.PlanktonTrack.KeepLockedMiss = Math.Clamp(value, 0, 60); OnPropertyChanged(); } }
    public float PlanktonMinIou { get => _config.PlanktonTrack.MinIou; set { _config.PlanktonTrack.MinIou = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }
    public float PlanktonMaxNormDist { get => _config.PlanktonTrack.MaxNormDist; set { _config.PlanktonTrack.MaxNormDist = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }

    // 压枪 / 扳机 / 辅助
    public bool RecoilEnabled { get => _config.Recoil.Enabled; set { _config.Recoil.Enabled = value; OnPropertyChanged(); } }
    public bool RecoilUseFirearmFile { get => _config.Recoil.UseFirearmFile; set { _config.Recoil.UseFirearmFile = value; OnPropertyChanged(); } }
    public string RecoilFirearmFile { get => _config.Recoil.FirearmFile; set { _config.Recoil.FirearmFile = value ?? ""; OnPropertyChanged(); } }
    public int RecoilTotalLengthPx { get => _config.Recoil.TotalLengthPx; set { _config.Recoil.TotalLengthPx = Math.Clamp(value, 1, 5000); OnPropertyChanged(); } }
    public int RecoilDelayMs { get => _config.Recoil.DelayMs; set { _config.Recoil.DelayMs = Math.Clamp(value, 0, 2000); OnPropertyChanged(); } }
    public float RecoilStrengthPxPerFrame { get => _config.Recoil.StrengthPxPerFrame; set { _config.Recoil.StrengthPxPerFrame = Math.Clamp(value, 0f, 50f); OnPropertyChanged(); } }
    public bool RecoilOnlyWhenTargetLocked { get => _config.Recoil.OnlyWhenTargetLocked; set { _config.Recoil.OnlyWhenTargetLocked = value; OnPropertyChanged(); } }

    public bool TriggerUnifiedParams { get => _config.Trigger.UnifiedParams; set { _config.Trigger.UnifiedParams = value; OnPropertyChanged(); } }
    public bool TriggerEnabled { get => _config.Trigger.Enabled; set { _config.Trigger.Enabled = value; OnPropertyChanged(); } }
    public int TriggerRangePercent { get => _config.Trigger.RangePercent; set { _config.Trigger.RangePercent = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public int TriggerCooldownMs { get => _config.Trigger.CooldownMs; set { _config.Trigger.CooldownMs = Math.Clamp(value, 0, 2000); OnPropertyChanged(); } }

    public bool FeatureMultiEnabled { get => _config.Features.MultiFunctionEnabled; set { _config.Features.MultiFunctionEnabled = value; OnPropertyChanged(); } }
    public bool FeatureDodgeEnabled { get => _config.Features.AutoDodgeEnabled; set { _config.Features.AutoDodgeEnabled = value; OnPropertyChanged(); } }
    public bool FeatureEspEnabled { get => _config.Features.EspEnabled; set { _config.Features.EspEnabled = value; OnPropertyChanged(); } }

    // PID 参数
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
    public int AimRangePercent { get => _config.AimRangePercent; set { _config.AimRangePercent = Math.Clamp(value, 10, 100); OnPropertyChanged(); } }
    public int TargetStickiness { get => _config.TargetStickiness; set { _config.TargetStickiness = Math.Clamp(value, 0, 100); OnPropertyChanged(); } }

    // LockOn 锁死
    public bool LockOnEnabled { get => _config.LockOnEnabled; set { _config.LockOnEnabled = value; OnPropertyChanged(); } }
    public int LockOnDistance { get => _config.LockOnDistance; set { _config.LockOnDistance = Math.Clamp(value, 1, 100); OnPropertyChanged(); } }
    public float LockOnMultiplier { get => _config.LockOnMultiplier; set { _config.LockOnMultiplier = Math.Clamp(value, 1f, 10f); OnPropertyChanged(); } }

    // 防抖
    public bool DebounceEnabled { get => _config.DebounceEnabled; set { _config.DebounceEnabled = value; OnPropertyChanged(); } }
    public int DebounceSize { get => _config.DebounceSize; set { _config.DebounceSize = Math.Clamp(value, 0, 50); OnPropertyChanged(); } }

    // 亚像素
    public bool SubPixelEnabled { get => _config.SubPixelEnabled; set { _config.SubPixelEnabled = value; OnPropertyChanged(); } }

    // 目标选择
    public float Location { get => _config.Location; set { _config.Location = Math.Clamp(value, 0f, 1f); OnPropertyChanged(); } }

    // 卡尔曼轨迹
    public bool KalmanTrackEnabled { get => _config.KalmanTrackEnabled; set { _config.KalmanTrackEnabled = value; OnPropertyChanged(); _pipeline?.Reset(); } }
    public int KalmanMaxLostFrames { get => _config.KalmanMaxLostFrames; set { _config.KalmanMaxLostFrames = Math.Clamp(value, 1, 10); OnPropertyChanged(); } }
    public int KalmanMinHits { get => _config.KalmanMinHits; set { _config.KalmanMinHits = Math.Clamp(value, 1, 5); OnPropertyChanged(); } }
    public float KalmanMatchThresholdPx { get => _config.KalmanMatchThresholdPx; set { _config.KalmanMatchThresholdPx = Math.Clamp(value, 10f, 300f); OnPropertyChanged(); } }
    public float KalmanVelocityLeadFrames { get => _config.KalmanVelocityLeadFrames; set { _config.KalmanVelocityLeadFrames = Math.Clamp(value, 0f, 3f); OnPropertyChanged(); } }
    public float KalmanProcessNoiseQ { get => _config.KalmanProcessNoiseQ; set { _config.KalmanProcessNoiseQ = Math.Clamp(value, 0.001f, 0.1f); OnPropertyChanged(); } }
    public float KalmanMeasurementNoiseR { get => _config.KalmanMeasurementNoiseR; set { _config.KalmanMeasurementNoiseR = Math.Clamp(value, 0.01f, 1.0f); OnPropertyChanged(); } }

    // 准心找色
    public bool CrosshairFinderEnabled
    {
        get => _config.CrosshairFinder.Enabled;
        set { _config.CrosshairFinder.Enabled = value; OnPropertyChanged(); OnPropertyChanged(nameof(CrosshairFoundStatus)); }
    }
    public int CrosshairScanRadius
    {
        get => _config.CrosshairFinder.ScanRadius;
        set { _config.CrosshairFinder.ScanRadius = Math.Clamp(value, 5, 200); OnPropertyChanged(); }
    }
    public int CrosshairMinMatchPixels
    {
        get => _config.CrosshairFinder.MinMatchPixels;
        set { _config.CrosshairFinder.MinMatchPixels = Math.Clamp(value, 1, 100); OnPropertyChanged(); }
    }
    // 开镜判断
    public bool ScopeCheckEnabled
    {
        get => _config.CrosshairFinder.ScopeCheckEnabled;
        set { _config.CrosshairFinder.ScopeCheckEnabled = value; OnPropertyChanged(); }
    }

    /// <summary>找色状态文字（UI 显示用）</summary>
    public string CrosshairFoundStatus => CrosshairFinderEnabled
        ? (_crosshairFound ? "✓ 已找到准星" : "✗ 未找到准星")
        : "找色未启用";

    /// <summary>色段列表（UI 直接绑定）</summary>
    public List<ColorSegment> CrosshairSegments => _config.CrosshairFinder.Segments;

    /// <summary>
    /// 吸取推理帧中心颜色（只暂存，不创建色段）
    /// </summary>
    public void PickCenterColor()
    {
        if (!TryGetLatestFrame(out var data, out int fw, out int fh, out int stride))
        {
            _host?.ShowStatus("尚未收到推理帧，请先开始推理");
            return;
        }

        int cx = fw / 2, cy = fh / 2;
        int off = cy * stride + cx * 4;
        if (off + 2 >= data.Length) { _host?.ShowStatus("吸色失败：帧数据越界"); return; }

        byte b = data[off], g = data[off + 1], r = data[off + 2];
        ColorSegment.RgbToHsv(r, g, b, out float h, out float s, out float v);

        _pickedR = r; _pickedG = g; _pickedB = b;
        _pickedH = h; _pickedS = s; _pickedV = v;
        HasPickedColor = true;
        OnPropertyChanged(nameof(PickedColorHsv));
        OnPropertyChanged(nameof(PickedColorRgb));
        _host?.ShowStatus($"已吸取推理帧中心颜色 H={h:F0} S={s:F0} V={v:F0}，点击[应用到新色段]创建");
    }

    /// <summary>
    /// 将暂存的吸取颜色应用为新色段（自动加容差）
    /// </summary>
    public void ApplyPickedColor()
    {
        if (!_hasPickedColor) return;

        var seg = new ColorSegment
        {
            Name = $"色段{CrosshairSegments.Count + 1}",
            Enabled = true,
            HMin = Math.Max(0f, _pickedH - 10f),
            HMax = Math.Min(360f, _pickedH + 10f),
            SMin = Math.Max(0f, _pickedS - 30f),
            SMax = Math.Min(255f, _pickedS + 30f),
            VMin = Math.Max(0f, _pickedV - 30f),
            VMax = Math.Min(255f, _pickedV + 30f),
        };

        CrosshairSegments.Add(seg);
        OnPropertyChanged(nameof(CrosshairSegments));
        _host?.ShowStatus($"已创建色段[{seg.Name}]，H={_pickedH:F0}±10 S={_pickedS:F0}±30 V={_pickedV:F0}±30");
    }

    private const string OverlayKeyCrosshair = "vtx_crosshair";

    internal void ClampAimButtonIndices()
    {
        _config.AimKey = Math.Clamp(_config.AimKey, 0, 6);
        _config.AimButton2 = Math.Clamp(_config.AimButton2, 0, 6);
        _config.AimButton3 = Math.Clamp(_config.AimButton3, 0, 6);
        _config.AimButton4 = Math.Clamp(_config.AimButton4, 0, 6);
        _config.AimButton5 = Math.Clamp(_config.AimButton5, 0, 6);
    }

    private bool IsAnyAimKeyPressed()
    {
        foreach (int k in new[] { _config.AimKey, _config.AimButton2, _config.AimButton3, _config.AimButton4, _config.AimButton5 })
        {
            if (k > 0 && IsButtonPressed(k)) return true;
        }
        return false;
    }

    private void UpdateAimUiOverlays(float cx, float cy, int frameWidth, int frameHeight)
    {
        if (!AimEnabled || (!ShowCrosshair && !ShowFov))
        {
            _host?.ClearOverlay(OverlayKeyAimUi);
            return;
        }

        var rects = new List<OverlayRect>();
        if (ShowCrosshair)
        {
            const float arm = 12f, th = 2f;
            rects.Add(new OverlayRect { X = cx, Y = cy, Width = arm * 2, Height = th, Centered = true, Thickness = 1, R = 200, G = 180, B = 255, A = 220 });
            rects.Add(new OverlayRect { X = cx, Y = cy, Width = th, Height = arm * 2, Centered = true, Thickness = 1, R = 200, G = 180, B = 255, A = 220 });
        }

        if (ShowFov)
        {
            int eff = Math.Clamp(AimRangePercent, 10, 100);
            float hw = frameWidth * eff / 200f;
            float hh = frameHeight * eff / 200f;
            const byte fr = 139, fg = 92, fb = 255;
            rects.Add(new OverlayRect { X = cx, Y = cy - hh, Width = hw * 2, Height = 2, Centered = true, Thickness = 1, R = fr, G = fg, B = fb, A = 160 });
            rects.Add(new OverlayRect { X = cx, Y = cy + hh, Width = hw * 2, Height = 2, Centered = true, Thickness = 1, R = fr, G = fg, B = fb, A = 160 });
            rects.Add(new OverlayRect { X = cx - hw, Y = cy, Width = 2, Height = hh * 2, Centered = true, Thickness = 1, R = fr, G = fg, B = fb, A = 160 });
            rects.Add(new OverlayRect { X = cx + hw, Y = cy, Width = 2, Height = hh * 2, Centered = true, Thickness = 1, R = fr, G = fg, B = fb, A = 160 });
        }

        _host?.SetOverlay(OverlayKeyAimUi, new PluginOverlay { Rects = rects });
    }

    private static float DetectionIou(Detection a, Detection b)
    {
        float ax0 = a.X - a.Width * 0.5f, ay0 = a.Y - a.Height * 0.5f, ax1 = a.X + a.Width * 0.5f, ay1 = a.Y + a.Height * 0.5f;
        float bx0 = b.X - b.Width * 0.5f, by0 = b.Y - b.Height * 0.5f, bx1 = b.X + b.Width * 0.5f, by1 = b.Y + b.Height * 0.5f;
        float ix0 = Math.Max(ax0, bx0), iy0 = Math.Max(ay0, by0), ix1 = Math.Min(ax1, bx1), iy1 = Math.Min(ay1, by1);
        if (ix1 <= ix0 || iy1 <= iy0) return 0f;
        float inter = (ix1 - ix0) * (iy1 - iy0);
        float u = a.Width * a.Height + b.Width * b.Height - inter;
        return u <= 0f ? 0f : inter / u;
    }

    private static float Dist2(Detection d, float cx, float cy)
    {
        float dx = d.X - cx, dy = d.Y - cy;
        return dx * dx + dy * dy;
    }

    private Detection PlanktonLastAsDet() => new()
    {
        X = _planktonLastX,
        Y = _planktonLastY,
        Width = _planktonLastW,
        Height = _planktonLastH,
        ClassId = _planktonLastClassId
    };

    private void CopyPlanktonLast(Detection d)
    {
        _planktonLastX = d.X;
        _planktonLastY = d.Y;
        _planktonLastW = d.Width;
        _planktonLastH = d.Height;
        _planktonLastClassId = d.ClassId;
        _planktonHasLast = true;
    }

    private void ApplyPlanktonCooldownReorder(List<Detection> topTargets, float cx, float cy)
    {
        var p = _config.PlanktonTrack;
        if (!p.Enabled)
        {
            _planktonHasLast = false;
            return;
        }
        if (topTargets.Count == 0) return;
        if (p.PreferNearestCrosshair)
            topTargets.Sort((a, b) => Dist2(a, cx, cy).CompareTo(Dist2(b, cx, cy)));

        var best = topTargets[0];
        if (!_planktonHasLast)
        {
            CopyPlanktonLast(best);
            _planktonLastSwitchUtc = DateTime.UtcNow;
            return;
        }

        var last = PlanktonLastAsDet();
        float iou = DetectionIou(best, last);
        if (iou < p.MinIou && (DateTime.UtcNow - _planktonLastSwitchUtc).TotalMilliseconds < p.TargetSwitchCooldownMs)
        {
            int idx = topTargets.FindIndex(d => DetectionIou(d, last) >= p.MinIou);
            if (idx > 0)
            {
                var hold = topTargets[idx];
                topTargets.RemoveAt(idx);
                topTargets.Insert(0, hold);
            }
        }
        else if (iou < p.MinIou)
            _planktonLastSwitchUtc = DateTime.UtcNow;

        CopyPlanktonLast(topTargets[0]);
    }

    /// <summary>
    /// SDK 每帧检测回调
    /// </summary>
    public void OnDetections(IReadOnlyList<Detection> detections, int frameWidth, int frameHeight)
    {
        // ── 准心找色（独立于自瞄开关，只要启用就每帧跑）──
        float cx = frameWidth / 2f;
        float cy = frameHeight / 2f;

        if (_config.CrosshairFinder.Enabled)
        {
            // 开镜判断：启用时只有按住任一自瞄键才跑找色
            bool aimKeyDown = !_config.CrosshairFinder.ScopeCheckEnabled || IsAnyAimKeyPressed();

            if (aimKeyDown && TryGetLatestFrame(out var frameData, out int fw, out int fh, out int fstride))
            {
                _crosshairFinder ??= new CrosshairFinder();
                var found = _crosshairFinder.Find(_config.CrosshairFinder, frameData, fw, fh, fstride);
                if (found.HasValue)
                {
                    cx = found.Value.x;
                    cy = found.Value.y;

                    if (!_crosshairFound) { _crosshairFound = true; OnPropertyChanged(nameof(CrosshairFoundStatus)); }

                    float armLen = 10f, thick = 2f;
                    _host?.SetOverlay(OverlayKeyCrosshair, new VortexVisual.Models.PluginOverlay
                    {
                        Rects = new[]
                        {
                            new VortexVisual.Models.OverlayRect { X = cx, Y = cy, Width = armLen * 2, Height = thick, Centered = true, Thickness = 1, R = 0, G = 255, B = 80, A = 230 },
                            new VortexVisual.Models.OverlayRect { X = cx, Y = cy, Width = thick, Height = armLen * 2, Centered = true, Thickness = 1, R = 0, G = 255, B = 80, A = 230 },
                        }
                    });
                }
                else
                {
                    if (_crosshairFound) { _crosshairFound = false; OnPropertyChanged(nameof(CrosshairFoundStatus)); }
                    _host?.ClearOverlay(OverlayKeyCrosshair);
                }
            }
            else
            {
                // 未按键（腰射）：基准回帧中心，清除 overlay
                if (_crosshairFound) { _crosshairFound = false; OnPropertyChanged(nameof(CrosshairFoundStatus)); }
                _host?.ClearOverlay(OverlayKeyCrosshair);
            }
        }
        else
        {
            _host?.ClearOverlay(OverlayKeyCrosshair);
        }

        UpdateAimUiOverlays(cx, cy, frameWidth, frameHeight);

        // ── 自瞄逻辑 ──
        if (!AimEnabled || !IsConnected || _pipeline == null) return;

        bool aimBtnDown = IsAnyAimKeyPressed();

        // 检测上升沿（按下瞬间）：计算本次实际延迟
        if (aimBtnDown && !_aimKeyWasDown)
        {
            _aimKeyPressTime = DateTime.UtcNow;
            int jitter = _config.DynamicDelayEnabled ? _delayRng.Next(-10, 11) : 0;
            int stat = _config.StatusJitterMaxMs > 0 ? _delayRng.Next(0, _config.StatusJitterMaxMs + 1) : 0;
            _currentAimDelay = Math.Max(0, _config.AimDelay + jitter + stat);
        }
        if (!aimBtnDown)
        {
            _aimKeyPressTime = null;
        }
        _aimKeyWasDown = aimBtnDown;

        if (!aimBtnDown) return;

        // 瞄准延迟：未到时间则跳过
        if (_aimKeyPressTime.HasValue &&
            (DateTime.UtcNow - _aimKeyPressTime.Value).TotalMilliseconds < _currentAimDelay)
            return;

        if (detections.Count == 0) return;

        var filtered = detections
            .Where(d => { var cfg = _config.GetClassConfig(d.ClassId); return cfg == null || cfg.Enabled; })
            .OrderByDescending(d => _config.GetClassConfig(d.ClassId)?.Priority ?? 0)
            .ToList();

        if (filtered.Count == 0) return;

        int topPriority = _config.GetClassConfig(filtered[0].ClassId)?.Priority ?? 0;
        var topTargets = filtered.Where(d => (_config.GetClassConfig(d.ClassId)?.Priority ?? 0) == topPriority).ToList();
        ApplyPlanktonCooldownReorder(topTargets, cx, cy);

        var boxes = DetectionConverter.Convert(topTargets);
        var indices = Enumerable.Range(0, boxes.Count).ToList();

        float location = _config.Location;
        if (topTargets.Count > 0)
        {
            var cls = _config.GetClassConfig(topTargets[0].ClassId);
            if (cls != null) location = cls.Location;
        }

        float origLocation = _config.Location;
        _config.Location = location;
        var result = _pipeline.Process(boxes, indices, cx, cy, _config);
        _config.Location = origLocation;

        if (result.ShouldMove)
            _device?.Move(result.MoveX, result.MoveY);
    }

    public void ToggleAim()
    {
        if (!IsConnected && !IsSendInput)
        {
            _host?.ShowStatus("请先连接设备");
            return;
        }
        if (IsSendInput && !IsConnected) ToggleConnection();
        AimEnabled = !AimEnabled;
        _host?.ShowStatus(AimEnabled ? "自瞄已开启" : "自瞄已关闭");
    }
}
