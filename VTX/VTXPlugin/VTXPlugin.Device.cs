using System.Collections.ObjectModel;
using System.IO;
using System.IO.Ports;

namespace VTXPlugin;

/// <summary>
/// 设备连接与键位轮询
/// </summary>
public partial class VTXPlugin
{
    private string _selectedDeviceType = "SendInput";
    private string _selectedComPort = "";
    private bool _isConnected;
    private string _connectionStatus = "未连接";
    private bool _isListening;

    private string _netIP = "192.168.1.10";
    private string _netPort = "1000";
    private string _netUUID = "25ABDBB2";
    private string _dhzIP = "192.168.8.88";
    private int _dhzPort = 1000;
    private int _dhzRandom = 100;
    private int _baudRate = 115200;
    private bool _makcuUpgrade4MBaud;

    private bool _manualModeEnabled;
    private bool _manualContinuousAim;
    private bool _manualContinuousTrigger;
    private bool _manualRequireCrosshairHit;
    private bool _manualRecoil;
    private bool _useUnifiedParams;
    private bool _useUnifiedTriggerParams;
    private bool _useUnifiedMacroParams;
    private bool _useUnifiedRecoilParams;

    public string[] DeviceTypes { get; } = { "SendInput", "MAKCU", "Net", "DhzBox" };
    public string[] AimButtons { get; } = { "无", "左键", "右键", "中键", "侧键1", "侧键2", "Shift" };
    public ObservableCollection<string> AvailableComPorts { get; } = new();

    public string SelectedDeviceType
    {
        get => _selectedDeviceType;
        set
        {
            if (_selectedDeviceType == value) return;
            if (IsConnected)
                Disconnect();
            _selectedDeviceType = value;
            OnPropertyChanged();
            OnPropertyChanged(nameof(IsSerialDevice));
            OnPropertyChanged(nameof(IsNetDevice));
            OnPropertyChanged(nameof(IsDhzDevice));
            OnPropertyChanged(nameof(IsSendInput));
            OnPropertyChanged(nameof(CanListen));
            RefreshComPorts();
            SaveDeviceConfig();
        }
    }

    public string SelectedComPort { get => _selectedComPort; set { _selectedComPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool IsConnected { get => _isConnected; set { _isConnected = value; OnPropertyChanged(); OnPropertyChanged(nameof(ConnectButtonText)); } }
    public string ConnectionStatus { get => _connectionStatus; set { _connectionStatus = value; OnPropertyChanged(); } }
    public bool IsListening { get => _isListening; set { _isListening = value; OnPropertyChanged(); } }

    public string ConnectButtonText => IsConnected ? "断开连接" : "连接设备";
    public bool IsSerialDevice => _selectedDeviceType == "MAKCU";
    public bool IsNetDevice => _selectedDeviceType == "Net";
    public bool IsDhzDevice => _selectedDeviceType == "DhzBox";
    public bool IsSendInput => _selectedDeviceType == "SendInput";
    public bool CanListen => _selectedDeviceType is "Net" or "MAKCU" or "DhzBox";

    public string NetIP { get => _netIP; set { _netIP = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string NetPort { get => _netPort; set { _netPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string NetUUID { get => _netUUID; set { _netUUID = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string DhzIP { get => _dhzIP; set { _dhzIP = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public int DhzPort { get => _dhzPort; set { _dhzPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public int DhzRandom { get => _dhzRandom; set { _dhzRandom = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public int BaudRate { get => _baudRate; set { _baudRate = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool MakcuUpgrade4MBaud { get => _makcuUpgrade4MBaud; set { _makcuUpgrade4MBaud = value; OnPropertyChanged(); SaveDeviceConfig(); } }

    public bool ManualModeEnabled
    {
        get => _manualModeEnabled;
        set
        {
            _manualModeEnabled = value;
            if (_manualModeEnabled)
            {
                UseUnifiedParams = true;
                UseUnifiedTriggerParams = true;
                UseUnifiedMacroParams = true;
                UseUnifiedRecoilParams = true;
            }
            OnPropertyChanged();
            SaveDeviceConfig();
        }
    }
    public bool ManualContinuousAim { get => _manualContinuousAim; set { _manualContinuousAim = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool ManualContinuousTrigger { get => _manualContinuousTrigger; set { _manualContinuousTrigger = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool ManualRequireCrosshairHit { get => _manualRequireCrosshairHit; set { _manualRequireCrosshairHit = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool ManualRecoil { get => _manualRecoil; set { _manualRecoil = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool UseUnifiedParams { get => _useUnifiedParams; set { _useUnifiedParams = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool UseUnifiedTriggerParams { get => _useUnifiedTriggerParams; set { _useUnifiedTriggerParams = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool UseUnifiedMacroParams { get => _useUnifiedMacroParams; set { _useUnifiedMacroParams = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool UseUnifiedRecoilParams { get => _useUnifiedRecoilParams; set { _useUnifiedRecoilParams = value; OnPropertyChanged(); SaveDeviceConfig(); } }

    public void RefreshComPorts()
    {
        AvailableComPorts.Clear();
        try
        {
            foreach (var p in SerialPort.GetPortNames()) AvailableComPorts.Add(p);
            if (AvailableComPorts.Count > 0 && string.IsNullOrEmpty(_selectedComPort))
                SelectedComPort = AvailableComPorts[0];
        }
        catch { }
        OnPropertyChanged(nameof(AvailableComPorts));
    }

    public void ToggleConnection()
    {
        if (IsConnected) Disconnect(); else Connect();
    }

    public void Connect()
    {
        if (_device == null) return;
        try
        {
            _device.DeviceType = _selectedDeviceType;
            if (IsSerialDevice)
            {
                if (string.IsNullOrEmpty(_selectedComPort)) { ConnectionStatus = "请选择COM端口"; return; }
                _device.KmboxComPort = int.Parse(_selectedComPort.Replace("COM", ""));
                _device.BaudRate = _baudRate;
                _device.MakcuUpgrade4MBaud = _makcuUpgrade4MBaud;
            }
            else if (IsNetDevice) { _device.KmboxIP = _netIP; _device.KmboxPort = _netPort; _device.KmboxUUID = _netUUID; }
            else if (IsDhzDevice) { _device.DhzIP = _dhzIP; _device.DhzPORT = _dhzPort; _device.DhzRANDOM = _dhzRandom; }

            _device.InitDevice();
            if (_device.DeviceInitialized)
            {
                IsConnected = true;
                ConnectionStatus = $"已连接 ({_selectedDeviceType})";
                _host?.ShowStatus($"设备已连接: {_selectedDeviceType}");
                StartListening();
            }
            else
            {
                ConnectionStatus = "连接失败";
                ClearButtonStates();
            }
        }
        catch (Exception ex)
        {
            ConnectionStatus = $"错误: {ex.Message}";
            ClearButtonStates();
        }
    }

    public void Disconnect()
    {
        AimEnabled = false;
        StopListening();
        if (!IsSendInput) _device?.Close();
        IsConnected = false;
        ConnectionStatus = "已断开";
        ClearButtonStates();
    }

    public void Reconnect()
    {
        try
        {
            Disconnect();
            Connect();
        }
        catch (Exception ex)
        {
            ConnectionStatus = $"重连失败: {ex.Message}";
        }
    }

    private void StartListening()
    {
        if (!IsConnected || _device == null || IsListening) return;
        if (!IsSendInput)
            _device.StartListening();
        IsListening = true;
        Task.Run(async () =>
        {
            while (IsListening && _device?.DeviceInitialized == true)
            {
                _host?.InvokeOnUI(UpdateButtonStates);
                await Task.Delay(10);
            }
        });
    }

    private void StopListening()
    {
        if (!IsListening) return;
        if (!IsSendInput)
            _device?.StopListening();
        IsListening = false;
    }

    private void UpdateButtonStates()
    {
        if (IsSendInput)
        {
            LeftButtonDown = GlobalKeyboardHook.IsMouseButtonDown(1);
            RightButtonDown = GlobalKeyboardHook.IsMouseButtonDown(2);
            MiddleButtonDown = GlobalKeyboardHook.IsMouseButtonDown(3);
            Side1ButtonDown = GlobalKeyboardHook.IsMouseButtonDown(4);
            Side2ButtonDown = GlobalKeyboardHook.IsMouseButtonDown(5);
            return;
        }

        if (_device == null) return;
        int left = _device.MonitorMouseLeft();
        int right = _device.MonitorMouseRight();
        int middle = _device.MonitorMouseMiddle();
        int side1 = _device.MonitorMouseSide1();
        int side2 = _device.MonitorMouseSide2();
        LeftButtonDown = left > 0;
        RightButtonDown = right > 0;
        MiddleButtonDown = middle > 0;
        Side1ButtonDown = side1 > 0;
        Side2ButtonDown = side2 > 0;
    }

    private void ClearButtonStates()
    {
        LeftButtonDown = false;
        RightButtonDown = false;
        MiddleButtonDown = false;
        Side1ButtonDown = false;
        Side2ButtonDown = false;
    }

    private bool _leftButtonDown, _rightButtonDown, _middleButtonDown, _side1ButtonDown, _side2ButtonDown;
    public bool LeftButtonDown { get => _leftButtonDown; set { _leftButtonDown = value; OnPropertyChanged(); } }
    public bool RightButtonDown { get => _rightButtonDown; set { _rightButtonDown = value; OnPropertyChanged(); } }
    public bool MiddleButtonDown { get => _middleButtonDown; set { _middleButtonDown = value; OnPropertyChanged(); } }
    public bool Side1ButtonDown { get => _side1ButtonDown; set { _side1ButtonDown = value; OnPropertyChanged(); } }
    public bool Side2ButtonDown { get => _side2ButtonDown; set { _side2ButtonDown = value; OnPropertyChanged(); } }

    public bool IsButtonPressed(int button)
    {
        if (button == 0) return false;
        if (button == 6) return GlobalKeyboardHook.IsShiftDown();
        if (IsSendInput) return GlobalKeyboardHook.IsMouseButtonDown(button);
        if (_device == null) return false;
        return button switch
        {
            1 => _device.MonitorMouseLeft() == 1,
            2 => _device.MonitorMouseRight() == 1,
            3 => _device.MonitorMouseMiddle() == 1,
            4 => _device.MonitorMouseSide1() == 1,
            5 => _device.MonitorMouseSide2() == 1,
            _ => false
        };
    }

    public void TestMove()
    {
        if (!IsConnected || _device == null) { _host?.ShowStatus("请先连接设备"); return; }
        _device.Move(100, 100);
        _host?.ShowStatus("Move(100, 100)");
    }

    private void LoadDeviceConfig()
    {
        try
        {
            if (!File.Exists(DeviceConfigPath)) return;
            var cfg = new Dictionary<string, string>();
            foreach (var line in File.ReadAllLines(DeviceConfigPath))
            {
                var t = line.Trim();
                if (string.IsNullOrEmpty(t) || t.StartsWith('#') || t.StartsWith(';')) continue;
                var idx = t.IndexOf('=');
                if (idx > 0) cfg[t[..idx].Trim()] = t[(idx + 1)..].Trim();
            }
            if (cfg.TryGetValue("DeviceType", out var dt) && DeviceTypes.Contains(dt)) _selectedDeviceType = dt;
            if (cfg.TryGetValue("ComPort", out var cp)) _selectedComPort = cp;
            if (cfg.TryGetValue("NetIP", out var ni)) _netIP = ni;
            if (cfg.TryGetValue("NetPort", out var np)) _netPort = np;
            if (cfg.TryGetValue("NetUUID", out var nu)) _netUUID = nu;
            if (cfg.TryGetValue("DhzIP", out var di)) _dhzIP = di;
            if (cfg.TryGetValue("DhzPort", out var dp) && int.TryParse(dp, out var dpv)) _dhzPort = dpv;
            if (cfg.TryGetValue("DhzRandom", out var dr) && int.TryParse(dr, out var drv)) _dhzRandom = drv;
            if (cfg.TryGetValue("BaudRate", out var br) && int.TryParse(br, out var brv)) _baudRate = brv;
            if (cfg.TryGetValue("MakcuUpgrade4MBaud", out var m4) && bool.TryParse(m4, out var m4v)) _makcuUpgrade4MBaud = m4v;

            if (cfg.TryGetValue("ManualModeEnabled", out var mm) && bool.TryParse(mm, out var mmv)) _manualModeEnabled = mmv;
            if (cfg.TryGetValue("ManualContinuousAim", out var ma) && bool.TryParse(ma, out var mav)) _manualContinuousAim = mav;
            if (cfg.TryGetValue("ManualContinuousTrigger", out var mt) && bool.TryParse(mt, out var mtv)) _manualContinuousTrigger = mtv;
            if (cfg.TryGetValue("ManualRequireCrosshairHit", out var mr) && bool.TryParse(mr, out var mrv)) _manualRequireCrosshairHit = mrv;
            if (cfg.TryGetValue("ManualRecoil", out var mrc) && bool.TryParse(mrc, out var mrcv)) _manualRecoil = mrcv;
            if (cfg.TryGetValue("UseUnifiedParams", out var upar) && bool.TryParse(upar, out var uparv)) _useUnifiedParams = uparv;
            if (cfg.TryGetValue("UseUnifiedTriggerParams", out var ut) && bool.TryParse(ut, out var utv)) _useUnifiedTriggerParams = utv;
            if (cfg.TryGetValue("UseUnifiedMacroParams", out var um) && bool.TryParse(um, out var umv)) _useUnifiedMacroParams = umv;
            if (cfg.TryGetValue("UseUnifiedRecoilParams", out var ur) && bool.TryParse(ur, out var urv)) _useUnifiedRecoilParams = urv;

            if (_manualModeEnabled)
            {
                _useUnifiedParams = true;
                _useUnifiedTriggerParams = true;
                _useUnifiedMacroParams = true;
                _useUnifiedRecoilParams = true;
            }
        }
        catch { }
    }

    private void SaveDeviceConfig()
    {
        try
        {
            File.WriteAllLines(DeviceConfigPath, new[]
            {
                "# 设备配置",
                $"DeviceType={_selectedDeviceType}",
                $"ComPort={_selectedComPort}",
                $"NetIP={_netIP}", $"NetPort={_netPort}", $"NetUUID={_netUUID}",
                $"DhzIP={_dhzIP}", $"DhzPort={_dhzPort}", $"DhzRandom={_dhzRandom}",
                $"BaudRate={_baudRate}",
                $"MakcuUpgrade4MBaud={_makcuUpgrade4MBaud}",
                $"ManualModeEnabled={_manualModeEnabled}",
                $"ManualContinuousAim={_manualContinuousAim}",
                $"ManualContinuousTrigger={_manualContinuousTrigger}",
                $"ManualRequireCrosshairHit={_manualRequireCrosshairHit}",
                $"ManualRecoil={_manualRecoil}",
                $"UseUnifiedParams={_useUnifiedParams}",
                $"UseUnifiedTriggerParams={_useUnifiedTriggerParams}",
                $"UseUnifiedMacroParams={_useUnifiedMacroParams}",
                $"UseUnifiedRecoilParams={_useUnifiedRecoilParams}",
            });
        }
        catch { }
    }
}
