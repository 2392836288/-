using System.IO;
using System.IO.Ports;

namespace DeviceControlPlugin;

/// <summary>
/// 设备控制插件 - 设备连接管理
/// </summary>
public partial class DeviceControlPlugin
{
    // 设备配置
    private static readonly string DeviceConfigPath = System.IO.Path.Combine(
        System.IO.Path.GetDirectoryName(typeof(DeviceControlPlugin).Assembly.Location) ?? "", "device_config.ini");
    private string _selectedDeviceType = "SendInput";
    private string _selectedComPort = "";
    private bool _isConnected;
    private string _connectionStatus = "未连接";
    private bool _isListening;
    
    // Net设备参数
    private string _netIP = "192.168.1.10";
    private string _netPort = "1000";
    private string _netUUID = "25ABDBB2";
    
    // DhzBox参数
    private string _dhzIP = "192.168.8.88";
    private int _dhzPort = 1000;
    
    // MAKCU 波特率
    private int _baudRate = 115200;
    
    // 鼠标按键状态
    private bool _leftButtonDown, _rightButtonDown, _middleButtonDown, _side1ButtonDown, _side2ButtonDown;
    
    // DEL 键监听
    private GlobalKeyboardHook? _keyboardHook;
    
    // 已禁用: BPro, Lurker, MoBox
    public string[] DeviceTypes { get; } = { "SendInput", "MAKCU", "Net", "DhzBox" };
    public string[] AimButtons { get; } = { "无", "左键", "右键", "中键", "侧键1", "侧键2" };
    
    public string SelectedDeviceType { get => _selectedDeviceType; set { if (_selectedDeviceType == value) return; _selectedDeviceType = value; OnPropertyChanged(); OnPropertyChanged(nameof(IsSerialDevice)); OnPropertyChanged(nameof(IsMAKCUDevice)); OnPropertyChanged(nameof(IsNetDevice)); OnPropertyChanged(nameof(IsDhzDevice)); OnPropertyChanged(nameof(CanListen)); RefreshComPorts(); SaveDeviceConfig(); } }
    public string SelectedComPort { get => _selectedComPort; set { if (_selectedComPort == value) return; _selectedComPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public bool IsConnected { get => _isConnected; set { _isConnected = value; OnPropertyChanged(); OnPropertyChanged(nameof(ConnectButtonText)); } }
    public string ConnectionStatus { get => _connectionStatus; set { _connectionStatus = value; OnPropertyChanged(); } }
    public bool IsListening { get => _isListening; set { _isListening = value; OnPropertyChanged(); } }
    
    public string ConnectButtonText => IsConnected ? "断开连接" : "连接设备";
    
    public bool IsSerialDevice => _selectedDeviceType == "MAKCU";
    public bool IsMAKCUDevice => _selectedDeviceType == "MAKCU";
    public bool IsNetDevice => _selectedDeviceType == "Net";
    public bool IsDhzDevice => _selectedDeviceType == "DhzBox";
    public bool IsSendInput => _selectedDeviceType == "SendInput";
    public bool CanListen => _selectedDeviceType is "Net" or "MAKCU" or "DhzBox";
    
    public string NetIP { get => _netIP; set { if (_netIP == value) return; _netIP = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string NetPort { get => _netPort; set { if (_netPort == value) return; _netPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string NetUUID { get => _netUUID; set { if (_netUUID == value) return; _netUUID = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public string DhzIP { get => _dhzIP; set { if (_dhzIP == value) return; _dhzIP = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public int DhzPort { get => _dhzPort; set { if (_dhzPort == value) return; _dhzPort = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    public int BaudRate { get => _baudRate; set { if (_baudRate == value) return; _baudRate = value; OnPropertyChanged(); SaveDeviceConfig(); } }
    
    public bool LeftButtonDown { get => _leftButtonDown; set { _leftButtonDown = value; OnPropertyChanged(); } }
    public bool RightButtonDown { get => _rightButtonDown; set { _rightButtonDown = value; OnPropertyChanged(); } }
    public bool MiddleButtonDown { get => _middleButtonDown; set { _middleButtonDown = value; OnPropertyChanged(); } }
    public bool Side1ButtonDown { get => _side1ButtonDown; set { _side1ButtonDown = value; OnPropertyChanged(); } }
    public bool Side2ButtonDown { get => _side2ButtonDown; set { _side2ButtonDown = value; OnPropertyChanged(); } }
    
    public List<string> AvailableComPorts { get; } = new();
    
    /// <summary>
    /// 加载设备配置
    /// </summary>
    private void LoadDeviceConfig()
    {
        try
        {
            if (!File.Exists(DeviceConfigPath)) return;
            
            var lines = File.ReadAllLines(DeviceConfigPath);
            var config = new Dictionary<string, string>();
            
            foreach (var line in lines)
            {
                var trimmed = line.Trim();
                if (string.IsNullOrEmpty(trimmed) || trimmed.StartsWith("#") || trimmed.StartsWith(";")) continue;
                
                var idx = trimmed.IndexOf('=');
                if (idx > 0)
                {
                    var key = trimmed.Substring(0, idx).Trim();
                    var value = trimmed.Substring(idx + 1).Trim();
                    config[key] = value;
                }
            }
            
            if (config.TryGetValue("DeviceType", out var deviceType) && DeviceTypes.Contains(deviceType))
                _selectedDeviceType = deviceType;
            if (config.TryGetValue("ComPort", out var comPort))
                _selectedComPort = comPort;
            if (config.TryGetValue("NetIP", out var netIP))
                _netIP = netIP;
            if (config.TryGetValue("NetPort", out var netPort))
                _netPort = netPort;
            if (config.TryGetValue("NetUUID", out var netUUID))
                _netUUID = netUUID;
            if (config.TryGetValue("DhzIP", out var dhzIP))
                _dhzIP = dhzIP;
            if (config.TryGetValue("DhzPort", out var dhzPort) && int.TryParse(dhzPort, out var dhzPortVal))
                _dhzPort = dhzPortVal;
            if (config.TryGetValue("BaudRate", out var baudRate) && int.TryParse(baudRate, out var baudRateVal))
                _baudRate = baudRateVal;
            
            OnPropertyChanged(nameof(SelectedDeviceType));
            OnPropertyChanged(nameof(SelectedComPort));
            OnPropertyChanged(nameof(NetIP));
            OnPropertyChanged(nameof(NetPort));
            OnPropertyChanged(nameof(NetUUID));
            OnPropertyChanged(nameof(DhzIP));
            OnPropertyChanged(nameof(DhzPort));
            OnPropertyChanged(nameof(BaudRate));
            OnPropertyChanged(nameof(IsSerialDevice));
            OnPropertyChanged(nameof(IsMAKCUDevice));
            OnPropertyChanged(nameof(IsNetDevice));
            OnPropertyChanged(nameof(IsDhzDevice));
            OnPropertyChanged(nameof(CanListen));
        }
        catch { }
    }
    
    /// <summary>
    /// 保存设备配置
    /// </summary>
    private void SaveDeviceConfig()
    {
        try
        {
            var lines = new List<string>
            {
                "# 设备控制插件配置",
                "# Device Control Plugin Configuration",
                "",
                "[General]",
                $"DeviceType={_selectedDeviceType}",
                $"ComPort={_selectedComPort}",
                "",
                "[Net]",
                $"NetIP={_netIP}",
                $"NetPort={_netPort}",
                $"NetUUID={_netUUID}",
                "",
                "[DhzBox]",
                $"DhzIP={_dhzIP}",
                $"DhzPort={_dhzPort}",
                "",
                "[MAKCU]",
                $"BaudRate={_baudRate}"
            };
            
            File.WriteAllLines(DeviceConfigPath, lines);
        }
        catch { }
    }
    
    public void RefreshComPorts()
    {
        AvailableComPorts.Clear();
        try 
        { 
            foreach (var port in SerialPort.GetPortNames()) 
                AvailableComPorts.Add(port); 
            if (AvailableComPorts.Count > 0 && string.IsNullOrEmpty(_selectedComPort)) 
                SelectedComPort = AvailableComPorts[0]; 
        } 
        catch { }
        OnPropertyChanged(nameof(AvailableComPorts));
    }

    public void ToggleConnection()
    {
        if (!IsVersionValid()) { _host?.ShowStatus(_versionCheckMessage); return; }
        
        if (IsSendInput)
        {
            if (!IsConnected)
            {
                _device!.DeviceType = "SendInput";
                _device.InitDevice();
                IsConnected = true;
                ConnectionStatus = "已连接 (SendInput)";
                _host?.ShowStatus("SendInput 已就绪");
            }
            else
            {
                Disconnect();
            }
            return;
        }
        if (IsConnected) Disconnect(); else Connect();
    }
    
    public void Connect()
    {
        if (_device == null) return;
        try
        {
            _device.DeviceType = _selectedDeviceType == "MAKCU" ? "MAKCU" : _selectedDeviceType;
            
            if (IsMAKCUDevice)
            {
                if (string.IsNullOrEmpty(_selectedComPort)) { ConnectionStatus = "请选择COM端口"; return; }
                int comNum = int.Parse(_selectedComPort.Replace("COM", ""));
                _device.KmboxComPort = comNum;
                _device.BaudRate = _baudRate;
            }
            else if (IsNetDevice) 
            { 
                _device.KmboxIP = _netIP; 
                _device.KmboxPort = _netPort; 
                _device.KmboxUUID = _netUUID; 
            }
            else if (IsDhzDevice) 
            { 
                _device.DhzIP = _dhzIP; 
                _device.DhzPORT = _dhzPort; 
            }
            
            _device.InitDevice();
            if (_device.DeviceInitialized) 
            { 
                IsConnected = true; 
                ConnectionStatus = $"已连接 ({_selectedDeviceType})"; 
                _host?.ShowStatus($"设备已连接: {_selectedDeviceType}"); 
            }
            else 
                ConnectionStatus = "连接失败";
        }
        catch (Exception ex) { ConnectionStatus = $"错误: {ex.Message}"; }
    }
    
    public void Disconnect() 
    { 
        AimEnabled = false; 
        if (!IsSendInput) _device?.Close(); 
        IsConnected = false; 
        ConnectionStatus = "已断开"; 
    }
    
    public void ToggleAim()
    {
        if (!IsVersionValid()) { _host?.ShowStatus(_versionCheckMessage); return; }
        
        if (IsSendInput && !IsConnected)
        {
            ToggleConnection();
        }
        if (!IsConnected) { _host?.ShowStatus("请先连接设备"); return; }
        AimEnabled = !AimEnabled;
        _host?.ShowStatus(AimEnabled ? "自瞄已开启" : "自瞄已关闭");
    }
    
    private void StartListening()
    {
        if (!IsConnected || _device == null || IsListening) return;
        _device.StartListening();
        IsListening = true;
        Task.Run(async () => 
        { 
            while (IsListening && _device != null && _device.DeviceInitialized) 
            { 
                UpdateButtonStates(); 
                await Task.Delay(10); 
            } 
        });
    }
    
    private void StopListening()
    {
        if (!IsListening) return;
        _device?.StopListening();
        IsListening = false;
        LeftButtonDown = RightButtonDown = MiddleButtonDown = Side1ButtonDown = Side2ButtonDown = false;
    }
    
    private void UpdateButtonStates()
    {
        if (_device == null) return;
        _host?.InvokeOnUI(() => {
            LeftButtonDown = _device.MonitorMouseLeft() == 1;
            RightButtonDown = _device.MonitorMouseRight() == 1;
            MiddleButtonDown = _device.MonitorMouseMiddle() == 1;
            Side1ButtonDown = _device.MonitorMouseSide1() == 1;
            Side2ButtonDown = _device.MonitorMouseSide2() == 1;
        });
    }
    
    private bool IsButtonPressed(int button)
    {
        if (button == 0) return false;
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
    
    private bool IsAimButtonPressed() => (AimButton == 0 && AimButton2 == 0) || IsButtonPressed(AimButton) || IsButtonPressed(AimButton2);
    
    public void TestMove()
    {
        if (!IsConnected || _device == null) { _host?.ShowStatus("请先连接设备"); return; }
        _device.Move(100, 100);
        _host?.ShowStatus("Move(100, 100)");
    }
}
