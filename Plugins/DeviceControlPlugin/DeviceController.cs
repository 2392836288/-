using AimbotLib.Interfaces;

namespace DeviceControlPlugin;

/// <summary>
/// 设备控制器 - 统一管理各种硬件设备
/// 实现 IMouseMover 接口以与 AimbotLib 集成
/// </summary>
public class DeviceController : IMouseMover
{
    public string DeviceType { get; set; } = "SendInput";

    // Net
    public string KmboxIP { get; set; } = "192.168.1.10";
    public string KmboxPort { get; set; } = "1000";
    public string KmboxUUID { get; set; } = "25ABDBB2";

    // MAKCU
    public int KmboxComPort { get; set; } = 3;
    public int BaudRate { get; set; } = 115200;

    // DhzBox
    public string DhzIP { get; set; } = "192.168.8.88";
    public int DhzPORT { get; set; } = 1000;
    public int DhzRANDOM { get; set; } = 100;
    public DhzBoxNet? DhzBoxInstance { get; private set; }

    public bool DeviceInitialized { get; private set; }
    public SerialCom ComPort { get; } = new();
    
    // MAKCU 按键状态
    private volatile bool _listeningRunning;
    private Thread? _listeningThread;
    private volatile byte _buttonMask; // 按键掩码: bit0=左键, bit1=右键, bit2=中键, bit3=侧键1, bit4=侧键2

    public void InitDevice()
    {
        DeviceInitialized = false;

        if (DeviceType == "SendInput")
        {
            DeviceInitialized = true;
        }
        else if (DeviceType == "Net")
        {
            int result = KmboxNet.Init(KmboxIP, KmboxPort, KmboxUUID);
            DeviceInitialized = result == 0;
        }
        else if (DeviceType == "MAKCU")
        {
            if (ComPort.IsOpen)
            {
                ComPort.Close();
                Thread.Sleep(100);
            }
            DeviceInitialized = ComPort.Open(KmboxComPort, BaudRate);
        }
        else if (DeviceType == "DhzBox")
        {
            bool success = false;
            DhzBoxInstance = new DhzBoxNet(DhzIP, DhzPORT, DhzRANDOM, ref success);
            DeviceInitialized = success;
        }
    }

    public void Move(int x, int y)
    {
        if (!DeviceInitialized) return;

        if (DeviceType == "SendInput")
        {
            SendInputDevice.Move(x, y);
        }
        else if (DeviceType == "Net")
        {
            KmboxNet.MouseMove((short)x, (short)y);
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Write($"km.move({x},{y})\n");
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Move(x, y);
        }
    }

    public void Close()
    {
        if (!DeviceInitialized) return;

        if (DeviceType == "SendInput")
        {
            // SendInput 不需要关闭
        }
        else if (DeviceType == "Net")
        {
            KmboxNet.Reboot();
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Close();
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Dispose();
            DhzBoxInstance = null;
        }
        DeviceInitialized = false;
    }

    public void LeftClick()
    {
        if (!DeviceInitialized) return;

        if (DeviceType == "SendInput")
        {
            SendInputDevice.LeftClick();
        }
        else if (DeviceType == "Net")
        {
            KmboxNet.MouseLeft(1);
            Thread.Sleep(10);
            KmboxNet.MouseLeft(0);
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Write("km.left(1)\n");
            Thread.Sleep(10);
            ComPort.Write("km.left(0)\n");
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Left(1);
            Thread.Sleep(10);
            DhzBoxInstance?.Left(0);
        }
    }

    public void LeftClickUp()
    {
        if (!DeviceInitialized) return;

        if (DeviceType == "SendInput")
        {
            SendInputDevice.LeftUp();
        }
        else if (DeviceType == "Net")
        {
            KmboxNet.MouseLeft(0);
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Write("km.left(0)\n");
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Left(0);
        }
    }

    public void LeftDown()
    {
        if (!DeviceInitialized) return;

        if (DeviceType == "SendInput")
        {
            SendInputDevice.LeftDown();
        }
        else if (DeviceType == "Net")
        {
            KmboxNet.MouseLeft(1);
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Write("km.left(1)\n");
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Left(1);
        }
    }
    
    // 监听功能
    public void StartListening()
    {
        if (!DeviceInitialized) return;
        
        if (DeviceType == "Net")
        {
            KmboxNet.Monitor(10000);
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Monitor(10000);
        }
        else if (DeviceType == "MAKCU")
        {
            if (_listeningRunning) return;
            _listeningRunning = true;
            _buttonMask = 0;
            
            _listeningThread = new Thread(MAKCUListeningThread) { IsBackground = true };
            _listeningThread.Start();
            
            Thread.Sleep(100);
            ComPort.Write("km.buttons(1)\n");
        }
    }
    
    public void StopListening()
    {
        if (!DeviceInitialized) return;
        
        if (DeviceType == "Net")
        {
            KmboxNet.Monitor(0);
        }
        else if (DeviceType == "DhzBox")
        {
            DhzBoxInstance?.Monitor(0);
        }
        else if (DeviceType == "MAKCU")
        {
            ComPort.Write("km.buttons(0)\n");
            _listeningRunning = false;
            _listeningThread?.Join(500);
            _buttonMask = 0;
        }
    }
    
    private void MAKCUListeningThread()
    {
        var buffer = new byte[256];
        var dataBuffer = "";
        
        while (_listeningRunning && DeviceInitialized)
        {
            int bytesRead = ComPort.Read(buffer, buffer.Length, 100);
            if (bytesRead > 0)
            {
                dataBuffer += System.Text.Encoding.ASCII.GetString(buffer, 0, bytesRead);
                
                // MAKCU 数据格式: km.<1字节掩码>\r\n>>>
                const string prefix = "km.";
                int pos;
                while ((pos = dataBuffer.IndexOf(prefix)) != -1)
                {
                    int dataStart = pos + prefix.Length;
                    if (dataStart >= dataBuffer.Length) break;
                    
                    char nextChar = dataBuffer[dataStart];
                    
                    // 跳过命令回显 (如 km.buttons(1))
                    if (nextChar >= 'a' && nextChar <= 'z')
                    {
                        int lineEnd = dataBuffer.IndexOf(">>>", dataStart);
                        if (lineEnd != -1)
                            dataBuffer = dataBuffer.Substring(lineEnd + 3);
                        else
                            break;
                        continue;
                    }
                    
                    // 解析按键掩码
                    _buttonMask = (byte)nextChar;
                    
                    int endPos = dataBuffer.IndexOf(">>>", dataStart);
                    if (endPos != -1)
                        dataBuffer = dataBuffer.Substring(endPos + 3);
                    else
                        dataBuffer = dataBuffer.Substring(dataStart + 1);
                }
                
                // 防止缓冲区过大
                if (dataBuffer.Length > 512 && dataBuffer.IndexOf("km.") == -1)
                    dataBuffer = "";
            }
            Thread.Sleep(5);
        }
    }
    
    public int MonitorMouseLeft()
    {
        if (!DeviceInitialized) return 0;
        if (DeviceType == "Net") return KmboxNet.MonitorMouseLeft();
        if (DeviceType == "DhzBox") return DhzBoxInstance?.IsDownLeft() == true ? 1 : 0;
        if (DeviceType == "MAKCU") return (_buttonMask & 0x01) != 0 ? 1 : 0;
        return 0;
    }
    
    public int MonitorMouseRight()
    {
        if (!DeviceInitialized) return 0;
        if (DeviceType == "Net") return KmboxNet.MonitorMouseRight();
        if (DeviceType == "DhzBox") return DhzBoxInstance?.IsDownRight() == true ? 1 : 0;
        if (DeviceType == "MAKCU") return (_buttonMask & 0x02) != 0 ? 1 : 0;
        return 0;
    }
    
    public int MonitorMouseMiddle()
    {
        if (!DeviceInitialized) return 0;
        if (DeviceType == "Net") return KmboxNet.MonitorMouseMiddle();
        if (DeviceType == "DhzBox") return DhzBoxInstance?.IsDownMiddle() == true ? 1 : 0;
        if (DeviceType == "MAKCU") return (_buttonMask & 0x04) != 0 ? 1 : 0;
        return 0;
    }
    
    public int MonitorMouseSide1()
    {
        if (!DeviceInitialized) return 0;
        if (DeviceType == "Net") return KmboxNet.MonitorMouseSide1();
        if (DeviceType == "DhzBox") return DhzBoxInstance?.IsDownSide1() == true ? 1 : 0;
        if (DeviceType == "MAKCU") return (_buttonMask & 0x08) != 0 ? 1 : 0;
        return 0;
    }
    
    public int MonitorMouseSide2()
    {
        if (!DeviceInitialized) return 0;
        if (DeviceType == "Net") return KmboxNet.MonitorMouseSide2();
        if (DeviceType == "DhzBox") return DhzBoxInstance?.IsDownSide2() == true ? 1 : 0;
        if (DeviceType == "MAKCU") return (_buttonMask & 0x10) != 0 ? 1 : 0;
        return 0;
    }
}
