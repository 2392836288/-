using System.Runtime.InteropServices;

namespace VTXPlugin;

/// <summary>
/// 设备控制器：SendInput / MAKCU / Net / DhzBox
/// </summary>
public class DeviceController
{
    public string DeviceType { get; set; } = "SendInput";

    // Net
    public string KmboxIP { get; set; } = "192.168.1.10";
    public string KmboxPort { get; set; } = "1000";
    public string KmboxUUID { get; set; } = "25ABDBB2";

    // MAKCU
    public int KmboxComPort { get; set; } = 3;
    public int BaudRate { get; set; } = 115200;
    public bool MakcuUpgrade4MBaud { get; set; }

    // DhzBox
    public string DhzIP { get; set; } = "192.168.8.88";
    public int DhzPORT { get; set; } = 1000;
    public int DhzRANDOM { get; set; } = 100;
    public DhzBoxNet? DhzBoxInstance { get; private set; }

    public bool DeviceInitialized { get; private set; }
    public SerialCom ComPort { get; } = new();

    // MAKCU 按键掩码
    private volatile bool _listeningRunning;
    private Thread? _listeningThread;
    private volatile byte _buttonMask;

    public void InitDevice()
    {
        DeviceInitialized = false;
        switch (DeviceType)
        {
            case "SendInput":
                DeviceInitialized = true;
                break;
            case "Net":
                DeviceInitialized = KmboxNet.Init(KmboxIP, KmboxPort, KmboxUUID) == 0;
                break;
            case "MAKCU":
                if (ComPort.IsOpen) { ComPort.Close(); Thread.Sleep(100); }
                DeviceInitialized = InitMakcu();
                break;
            case "DhzBox":
                bool ok = false;
                DhzBoxInstance = new DhzBoxNet(DhzIP, DhzPORT, DhzRANDOM, ref ok);
                DeviceInitialized = ok;
                break;
        }
    }

    private bool InitMakcu()
    {
        int baud = Math.Clamp(BaudRate, 9600, 4000000);
        if (MakcuUpgrade4MBaud && baud != 4000000)
        {
            if (!ComPort.Open(KmboxComPort, baud)) return false;
            byte[] cmd = { 0xDE, 0xAD, 0x05, 0x00, 0xA5, 0x00, 0x09, 0x3D, 0x00 };
            ComPort.Write(cmd, cmd.Length);
            Thread.Sleep(600);
            ComPort.Close();
            Thread.Sleep(120);
            return ComPort.Open(KmboxComPort, 4000000);
        }
        return ComPort.Open(KmboxComPort, baud);
    }

    public void Move(int x, int y)
    {
        if (!DeviceInitialized) return;
        switch (DeviceType)
        {
            case "SendInput": SendInputDevice.Move(x, y); break;
            case "Net": KmboxNet.MouseMove((short)x, (short)y); break;
            case "MAKCU": ComPort.Write($"km.move({x},{y})\n"); break;
            case "DhzBox": DhzBoxInstance?.Move(x, y); break;
        }
    }

    public void Close()
    {
        if (!DeviceInitialized) return;
        switch (DeviceType)
        {
            case "Net": KmboxNet.Reboot(); break;
            case "MAKCU": ComPort.Close(); break;
            case "DhzBox": DhzBoxInstance?.Dispose(); DhzBoxInstance = null; break;
        }
        DeviceInitialized = false;
    }

    public void LeftClick()
    {
        if (!DeviceInitialized) return;
        switch (DeviceType)
        {
            case "SendInput": SendInputDevice.LeftClick(); break;
            case "Net": KmboxNet.MouseLeft(1); Thread.Sleep(10); KmboxNet.MouseLeft(0); break;
            case "MAKCU": ComPort.Write("km.left(1)\n"); Thread.Sleep(10); ComPort.Write("km.left(0)\n"); break;
            case "DhzBox": DhzBoxInstance?.Left(1); Thread.Sleep(10); DhzBoxInstance?.Left(0); break;
        }
    }

    public void StartListening()
    {
        if (!DeviceInitialized) return;
        switch (DeviceType)
        {
            case "Net": KmboxNet.Monitor(10000); break;
            case "DhzBox": DhzBoxInstance?.Monitor(10000); break;
            case "MAKCU":
                if (_listeningRunning) return;
                _listeningRunning = true;
                _buttonMask = 0;
                _listeningThread = new Thread(MAKCUListeningThread) { IsBackground = true };
                _listeningThread.Start();
                Thread.Sleep(100);
                ComPort.Write("km.buttons(1)\n");
                break;
        }
    }

    public void StopListening()
    {
        if (!DeviceInitialized) return;
        switch (DeviceType)
        {
            case "Net": KmboxNet.Monitor(0); break;
            case "DhzBox": DhzBoxInstance?.Monitor(0); break;
            case "MAKCU":
                ComPort.Write("km.buttons(0)\n");
                _listeningRunning = false;
                _listeningThread?.Join(500);
                _buttonMask = 0;
                break;
        }
    }

    private void MAKCUListeningThread()
    {
        var buffer = new byte[256];
        var dataBuffer = "";
        while (_listeningRunning && DeviceInitialized)
        {
            int n = ComPort.Read(buffer, buffer.Length, 100);
            if (n > 0)
            {
                dataBuffer += System.Text.Encoding.ASCII.GetString(buffer, 0, n);
                const string prefix = "km.";
                int pos;
                while ((pos = dataBuffer.IndexOf(prefix)) != -1)
                {
                    int start = pos + prefix.Length;
                    if (start >= dataBuffer.Length) break;
                    char c = dataBuffer[start];
                    if (c >= 'a' && c <= 'z')
                    {
                        int end = dataBuffer.IndexOf(">>>", start);
                        if (end != -1) dataBuffer = dataBuffer[(end + 3)..];
                        else break;
                        continue;
                    }
                    _buttonMask = (byte)c;
                    int endPos = dataBuffer.IndexOf(">>>", start);
                    dataBuffer = endPos != -1 ? dataBuffer[(endPos + 3)..] : dataBuffer[(start + 1)..];
                }
                if (dataBuffer.Length > 512 && dataBuffer.IndexOf("km.") == -1)
                    dataBuffer = "";
            }
            Thread.Sleep(5);
        }
    }

    public int MonitorMouseLeft() => DeviceType switch
    {
        "Net" => KmboxNet.MonitorMouseLeft(),
        "DhzBox" => DhzBoxInstance?.IsDownLeft() == true ? 1 : 0,
        "MAKCU" => (_buttonMask & 0x01) != 0 ? 1 : 0,
        _ => 0
    };

    public int MonitorMouseRight() => DeviceType switch
    {
        "Net" => KmboxNet.MonitorMouseRight(),
        "DhzBox" => DhzBoxInstance?.IsDownRight() == true ? 1 : 0,
        "MAKCU" => (_buttonMask & 0x02) != 0 ? 1 : 0,
        _ => 0
    };

    public int MonitorMouseMiddle() => DeviceType switch
    {
        "Net" => KmboxNet.MonitorMouseMiddle(),
        "DhzBox" => DhzBoxInstance?.IsDownMiddle() == true ? 1 : 0,
        "MAKCU" => (_buttonMask & 0x04) != 0 ? 1 : 0,
        _ => 0
    };

    public int MonitorMouseSide1() => DeviceType switch
    {
        "Net" => KmboxNet.MonitorMouseSide1(),
        "DhzBox" => DhzBoxInstance?.IsDownSide1() == true ? 1 : 0,
        "MAKCU" => (_buttonMask & 0x08) != 0 ? 1 : 0,
        _ => 0
    };

    public int MonitorMouseSide2() => DeviceType switch
    {
        "Net" => KmboxNet.MonitorMouseSide2(),
        "DhzBox" => DhzBoxInstance?.IsDownSide2() == true ? 1 : 0,
        "MAKCU" => (_buttonMask & 0x10) != 0 ? 1 : 0,
        _ => 0
    };
}
