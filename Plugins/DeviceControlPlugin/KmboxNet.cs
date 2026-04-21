using System.Net;
using System.Net.Sockets;
using System.Runtime.InteropServices;

namespace DeviceControlPlugin;

public static class KmboxNet
{
    private const uint CMD_CONNECT = 0xaf3c2828;
    private const uint CMD_MOUSE_MOVE = 0xaede7345;
    private const uint CMD_MOUSE_LEFT = 0x9823AE8D;
    private const uint CMD_REBOOT = 0xaa8855aa;

    public const int ERR_CREAT_SOCKET = -9000;
    public const int ERR_NET_RX_TIMEOUT = -8997;
    public const int ERR_NET_CMD = -8996;
    public const int ERR_NET_PTS = -8995;

    private static Socket? _socket;
    private static IPEndPoint? _serverEndPoint;
    private static uint _mac;
    private static uint _indexPts;
    private static readonly Random _random = new();
    private static SoftMouse _softMouse = new();

    [StructLayout(LayoutKind.Sequential, Pack = 1)]
    private struct CmdHead
    {
        public uint Mac;
        public uint Rand;
        public uint IndexPts;
        public uint Cmd;
    }

    private struct SoftMouse
    {
        public int Button;
        public int X;
        public int Y;
        public int Wheel;
        public int[] Point;

        public SoftMouse()
        {
            Button = 0; X = 0; Y = 0; Wheel = 0;
            Point = new int[10];
        }
    }

    private static uint StrToHex(string src)
    {
        uint result = 0;
        for (int i = 0; i < 4 && i * 2 + 1 < src.Length; i++)
        {
            string byteStr = src.Substring(i * 2, 2);
            byte b = Convert.ToByte(byteStr, 16);
            result |= (uint)b << (24 - i * 8);
        }
        return result;
    }


    private static byte[] BuildPacket(CmdHead head, byte[]? data = null)
    {
        int dataLen = data?.Length ?? 0;
        byte[] packet = new byte[16 + dataLen];
        BitConverter.GetBytes(head.Mac).CopyTo(packet, 0);
        BitConverter.GetBytes(head.Rand).CopyTo(packet, 4);
        BitConverter.GetBytes(head.IndexPts).CopyTo(packet, 8);
        BitConverter.GetBytes(head.Cmd).CopyTo(packet, 12);
        data?.CopyTo(packet, 16);
        return packet;
    }

    private static byte[] BuildMouseData(SoftMouse mouse)
    {
        byte[] data = new byte[56]; // 4 + 4 + 4 + 4 + 10*4 = 56 bytes
        BitConverter.GetBytes(mouse.Button).CopyTo(data, 0);
        BitConverter.GetBytes(mouse.X).CopyTo(data, 4);
        BitConverter.GetBytes(mouse.Y).CopyTo(data, 8);
        BitConverter.GetBytes(mouse.Wheel).CopyTo(data, 12);
        if (mouse.Point != null)
        {
            for (int i = 0; i < 10 && i < mouse.Point.Length; i++)
            {
                BitConverter.GetBytes(mouse.Point[i]).CopyTo(data, 16 + i * 4);
            }
        }
        return data;
    }

    private static int SendAndReceive(byte[] packet, int timeout = 3000)
    {
        if (_socket == null || _serverEndPoint == null) return ERR_CREAT_SOCKET;
        try
        {
            _socket.SendTo(packet, _serverEndPoint);
            byte[] buffer = new byte[1024];
            EndPoint remoteEP = new IPEndPoint(IPAddress.Any, 0);
            _socket.ReceiveTimeout = timeout;
            int received = _socket.ReceiveFrom(buffer, ref remoteEP);
            if (received < 16) return ERR_NET_RX_TIMEOUT;
            uint rxCmd = BitConverter.ToUInt32(buffer, 12);
            uint rxPts = BitConverter.ToUInt32(buffer, 8);
            uint txCmd = BitConverter.ToUInt32(packet, 12);
            uint txPts = BitConverter.ToUInt32(packet, 8);
            if (rxCmd != txCmd) return ERR_NET_CMD;
            if (rxPts != txPts) return ERR_NET_PTS;
            return 0;
        }
        catch (SocketException) { return ERR_NET_RX_TIMEOUT; }
    }

    public static int Init(string ip, string port, string mac)
    {
        try
        {
            _socket?.Close();
            _socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            _serverEndPoint = new IPEndPoint(IPAddress.Parse(ip), int.Parse(port));
            _mac = StrToHex(mac);
            _indexPts = 0;
            _softMouse = new SoftMouse();

            var head = new CmdHead { Mac = _mac, Rand = (uint)_random.Next(), IndexPts = 0, Cmd = CMD_CONNECT };
            byte[] packet = BuildPacket(head);
            Thread.Sleep(20);
            return SendAndReceive(packet);
        }
        catch { return ERR_CREAT_SOCKET; }
    }

    public static int MouseMove(short x, short y)
    {
        if (_socket == null) return ERR_CREAT_SOCKET;
        _indexPts++;
        var head = new CmdHead { Mac = _mac, Rand = (uint)_random.Next(), IndexPts = _indexPts, Cmd = CMD_MOUSE_MOVE };
        _softMouse.X = x;
        _softMouse.Y = y;
        byte[] mouseData = BuildMouseData(_softMouse);
        byte[] packet = BuildPacket(head, mouseData);
        _softMouse.X = 0;
        _softMouse.Y = 0;
        return SendAndReceive(packet);
    }

    public static int MouseLeft(int isDown)
    {
        if (_socket == null) return ERR_CREAT_SOCKET;
        _indexPts++;
        var head = new CmdHead { Mac = _mac, Rand = (uint)_random.Next(), IndexPts = _indexPts, Cmd = CMD_MOUSE_LEFT };
        _softMouse.Button = isDown != 0 ? (_softMouse.Button | 0x01) : (_softMouse.Button & ~0x01);
        byte[] mouseData = BuildMouseData(_softMouse);
        byte[] packet = BuildPacket(head, mouseData);
        return SendAndReceive(packet);
    }

    public static int Reboot()
    {
        if (_socket == null) return ERR_CREAT_SOCKET;
        _indexPts++;
        var head = new CmdHead { Mac = _mac, Rand = (uint)_random.Next(), IndexPts = _indexPts, Cmd = CMD_REBOOT };
        byte[] packet = BuildPacket(head);
        int result = SendAndReceive(packet);
        _socket?.Close();
        _socket = null;
        return result;
    }
    
    // 监听功能
    private const uint CMD_MONITOR = 0x27388020;
    private const int MONITOR_BEGIN = 1;
    private const int MONITOR_OK = 2;
    private const int MONITOR_EXIT = 0;
    
    private static int _monitorRun = 0;
    private static byte _hwMouseButtons = 0;
    private static Thread? _monitorThread;
    
    public static int Monitor(int enable)
    {
        if (_socket == null || _serverEndPoint == null) return ERR_CREAT_SOCKET;
        
        _indexPts++;
        var head = new CmdHead
        {
            Mac = _mac,
            Rand = enable != 0 ? (uint)((_serverEndPoint.Port + 1) | (0xaa55 << 16)) : 0,
            IndexPts = _indexPts,
            Cmd = CMD_MONITOR
        };
        
        byte[] packet = BuildPacket(head);
        int result = SendAndReceive(packet);
        
        if (enable != 0)
        {
            if (_monitorThread == null || !_monitorThread.IsAlive)
            {
                _monitorRun = MONITOR_BEGIN;
                _monitorThread = new Thread(() => MonitorThreadProc(_serverEndPoint.Port + 1)) { IsBackground = true };
                _monitorThread.Start();
                while (_monitorRun != MONITOR_OK) Thread.Sleep(10);
            }
        }
        else
        {
            _monitorRun = MONITOR_EXIT;
        }
        
        return result;
    }
    
    private static void MonitorThreadProc(int port)
    {
        try
        {
            using var sock = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            sock.Bind(new IPEndPoint(IPAddress.Any, port));
            sock.ReceiveTimeout = 100;
            _monitorRun = MONITOR_OK;
            
            byte[] buffer = new byte[1024];
            EndPoint remoteEP = new IPEndPoint(IPAddress.Any, 0);
            
            while (_monitorRun == MONITOR_OK)
            {
                try
                {
                    int received = sock.ReceiveFrom(buffer, ref remoteEP);
                    if (received >= 8) _hwMouseButtons = buffer[1];
                }
                catch (SocketException) { }
            }
        }
        catch { }
    }
    
    public static int MonitorMouseLeft() => _monitorRun != MONITOR_OK ? -1 : (_hwMouseButtons & 0x01) != 0 ? 1 : 0;
    public static int MonitorMouseMiddle() => _monitorRun != MONITOR_OK ? -1 : (_hwMouseButtons & 0x04) != 0 ? 1 : 0;
    public static int MonitorMouseRight() => _monitorRun != MONITOR_OK ? -1 : (_hwMouseButtons & 0x02) != 0 ? 1 : 0;
    public static int MonitorMouseSide1() => _monitorRun != MONITOR_OK ? -1 : (_hwMouseButtons & 0x08) != 0 ? 1 : 0;
    public static int MonitorMouseSide2() => _monitorRun != MONITOR_OK ? -1 : (_hwMouseButtons & 0x10) != 0 ? 1 : 0;
}
