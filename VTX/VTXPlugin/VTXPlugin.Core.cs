using System.ComponentModel;
using System.Runtime.CompilerServices;
using System.Windows;
using VortexVisual.Models;
using VortexVisual.Services;
using VTXLib;
using VTXLib.Models;

namespace VTXPlugin;

/// <summary>
/// 插件入口（检测回调、设备、配置）
/// </summary>
public partial class VTXPlugin : IYoloPlugin, IFramePlugin, INotifyPropertyChanged
{
    public string Name => "VTX";
    public string Description => "WhizKid 参数模型 · 自瞄 / 设备 / 找色";
    public string Version => "1.0";
    public string Author => "VTX";

    private IPluginHost? _host;
    private bool _isEnabled;
    private DeviceController? _device;
    private FrameworkElement? _settingsView;
    private SettingsWindow? _settingsWindow;

    // 核心算法
    private AimPipeline? _pipeline;
    private AimConfig _config = new();

    // 配置文件路径
    private static readonly string ConfigDir = System.IO.Path.Combine(
        System.IO.Path.GetDirectoryName(typeof(VTXPlugin).Assembly.Location) ?? "", "config");
    private static readonly string DeviceConfigPath = System.IO.Path.Combine(
        System.IO.Path.GetDirectoryName(typeof(VTXPlugin).Assembly.Location) ?? "", "device_config.ini");
    private string _currentConfigName = "default";

    // 模型类别
    private List<string> _classNames = new();

    // 键盘钩子
    private GlobalKeyboardHook? _keyboardHook;

    // 最新推理帧缓存（用于找色和吸色）
    private byte[]? _latestFrame;
    private int _latestFrameWidth;
    private int _latestFrameHeight;
    private int _latestFrameStride;
    private readonly object _frameLock = new();

    public bool IsEnabled { get => _isEnabled; set => _isEnabled = value; }

    public event PropertyChangedEventHandler? PropertyChanged;

    public void Initialize(IPluginHost host)
    {
        _host = host;
        _device = new DeviceController();
        _config = AimConfig.Load(GetConfigPath(_currentConfigName));
        ClampAimButtonIndices();
        _pipeline = new AimPipeline();

        System.IO.Directory.CreateDirectory(ConfigDir);
        LoadDeviceConfig();
        RefreshComPorts();

        if (host.AllClassNames?.Count > 0)
        {
            _classNames = host.AllClassNames.ToList();
            SyncClassConfigs();
        }

        _keyboardHook = new GlobalKeyboardHook();
        _keyboardHook.OnDeleteKeyPressed += () => _host?.InvokeOnUI(ToggleAim);
        _keyboardHook.Start();
    }

    public void Start() => _host?.ShowStatus($"{Name} 已启动");

    public void Stop()
    {
        AimEnabled = false;
        Disconnect();
        _pipeline?.Reset();
        _host?.ClearOverlay("vtx_crosshair");
        _host?.ClearOverlay("vtx_aim_ui");
    }

    public void OnModelLoaded(string modelName, int classCount, IReadOnlyList<string> classNames)
    {
        _classNames = classNames.ToList();
        SyncClassConfigs();
        _host?.ShowStatus($"模型已加载: {modelName}, {classCount} 个类别");
    }

    /// <summary>IFramePlugin：缓存最新推理帧（采集线程，必须快速返回）</summary>
    public void OnFrame(byte[] bgraData, int width, int height, int stride)
    {
        lock (_frameLock)
        {
            int needed = height * stride;
            if (_latestFrame == null || _latestFrame.Length < needed)
                _latestFrame = new byte[needed];
            Buffer.BlockCopy(bgraData, 0, _latestFrame, 0, needed);
            _latestFrameWidth  = width;
            _latestFrameHeight = height;
            _latestFrameStride = stride;
        }
    }

    /// <summary>安全地复制最新帧数据（供吸色/找色使用）</summary>
    internal bool TryGetLatestFrame(out byte[] data, out int w, out int h, out int stride)
    {
        lock (_frameLock)
        {
            if (_latestFrame == null || _latestFrameWidth == 0)
            {
                data = Array.Empty<byte>(); w = 0; h = 0; stride = 0;
                return false;
            }
            int len = _latestFrameHeight * _latestFrameStride;
            data = new byte[len];
            Buffer.BlockCopy(_latestFrame, 0, data, 0, len);
            w = _latestFrameWidth; h = _latestFrameHeight; stride = _latestFrameStride;
            return true;
        }
    }

    public void Dispose()
    {
        Stop();
        _keyboardHook?.Dispose();
        CloseSettingsWindow();
    }

    private void SyncClassConfigs()
    {
        var existing = _config.Classes.ToDictionary(c => c.ClassId);
        for (int i = 0; i < _classNames.Count; i++)
        {
            if (!existing.ContainsKey(i))
                _config.Classes.Add(new VTXLib.ClassConfig { ClassId = i, ClassName = _classNames[i] });
            else
                existing[i].ClassName = _classNames[i];
        }
    }

    private string GetConfigPath(string name)
        => System.IO.Path.Combine(ConfigDir, $"{name}.json");

    protected void OnPropertyChanged([CallerMemberName] string? name = null)
        => PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(name));
}
