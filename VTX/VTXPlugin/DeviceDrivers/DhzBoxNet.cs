using System.Net;
using System.Net.Sockets;
using System.Text;

namespace VTXPlugin;

public class DhzBoxNet : IDisposable
{
    private readonly string _ip;
    private readonly int _port;
    private readonly int _random;
    private bool _disposed;

    public DhzBoxNet(string ip, int port, int random, ref bool connectionSuccess)
    {
        _ip = ip; _port = port; _random = random;
        connectionSuccess = UdpSender(EncryptString("move(0,0)"));
    }

    private string EncryptString(string str)
    {
        var sb = new System.Text.StringBuilder();
        foreach (char ch in str)
        {
            if (char.IsLower(ch)) sb.Append((char)((ch - 'a' + _random) % 26 + 'a'));
            else if (char.IsUpper(ch)) sb.Append((char)((ch - 'A' + _random) % 26 + 'A'));
            else sb.Append(ch);
        }
        return sb.ToString();
    }

    private bool UdpSender(string message)
    {
        try
        {
            using var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            socket.ReceiveTimeout = 50;
            var serverAddr = new IPEndPoint(IPAddress.Parse(_ip), _port);
            byte[] data = Encoding.ASCII.GetBytes(message);
            socket.SendTo(data, serverAddr);
            byte[] buffer = new byte[1024];
            EndPoint remoteEP = new IPEndPoint(IPAddress.Any, 0);
            int received = socket.ReceiveFrom(buffer, ref remoteEP);
            return received > 0;
        }
        catch { return false; }
    }

    public void Move(int x, int y) => UdpSender(EncryptString($"move({x},{y})"));
    public void Left(int state) => UdpSender(EncryptString($"left({state})"));

    private volatile bool _receiverFlag;
    private volatile int _leftState, _rightState, _middleState, _side1State, _side2State;
    private Thread? _receiverThread;

    public void Monitor(int port)
    {
        if (port == 0) { UdpSender(EncryptString("monitor(0)")); _receiverFlag = false; }
        else
        {
            UdpSender(EncryptString($"monitor({port})"));
            _receiverFlag = true;
            _receiverThread = new Thread(() => UdpReceiver(port)) { IsBackground = true };
            _receiverThread.Start();
        }
    }

    private void UdpReceiver(int port)
    {
        try
        {
            using var socket = new Socket(AddressFamily.InterNetwork, SocketType.Dgram, ProtocolType.Udp);
            socket.Bind(new IPEndPoint(IPAddress.Any, port));
            socket.ReceiveTimeout = 100;
            byte[] buffer = new byte[1024];
            EndPoint remoteEP = new IPEndPoint(IPAddress.Any, 0);
            while (_receiverFlag)
            {
                try
                {
                    int received = socket.ReceiveFrom(buffer, ref remoteEP);
                    if (received > 0) ParseState(Encoding.ASCII.GetString(buffer, 0, received));
                }
                catch (SocketException) { }
            }
        }
        catch { }
    }

    private void ParseState(string msg)
    {
        try
        {
            string[] parts = msg.Split('|');
            if (parts.Length >= 5)
            {
                _leftState = int.Parse(parts[0]);
                _middleState = int.Parse(parts[1]);
                _rightState = int.Parse(parts[2]);
                _side1State = int.Parse(parts[3]);
                _side2State = int.Parse(parts[4]);
            }
        }
        catch { _leftState = _rightState = _middleState = _side1State = _side2State = 0; }
    }

    public bool IsDownLeft() => _leftState != 0;
    public bool IsDownMiddle() => _middleState != 0;
    public bool IsDownRight() => _rightState != 0;
    public bool IsDownSide1() => _side1State != 0;
    public bool IsDownSide2() => _side2State != 0;

    public void Dispose()
    {
        if (!_disposed) { _receiverFlag = false; _receiverThread?.Join(1000); _disposed = true; }
    }
}
