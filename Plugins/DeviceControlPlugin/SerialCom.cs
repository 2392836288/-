using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;

namespace DeviceControlPlugin;

/// <summary>
/// 串口通信类 - 使用 Windows API 实现，与 C++ 版本行为一致
/// </summary>
public class SerialCom : IDisposable
{
    private SafeFileHandle? _handle;
    private FileStream? _stream;
    private readonly object _lock = new();
    private bool _disposed;

    // Windows API
    [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Auto)]
    private static extern SafeFileHandle CreateFile(
        string lpFileName, uint dwDesiredAccess, uint dwShareMode,
        IntPtr lpSecurityAttributes, uint dwCreationDisposition,
        uint dwFlagsAndAttributes, IntPtr hTemplateFile);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetCommState(SafeFileHandle hFile, ref DCB lpDCB);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool SetCommState(SafeFileHandle hFile, ref DCB lpDCB);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool GetCommTimeouts(SafeFileHandle hFile, ref COMMTIMEOUTS lpCommTimeouts);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool SetCommTimeouts(SafeFileHandle hFile, ref COMMTIMEOUTS lpCommTimeouts);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool SetupComm(SafeFileHandle hFile, uint dwInQueue, uint dwOutQueue);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool PurgeComm(SafeFileHandle hFile, uint dwFlags);

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool ClearCommError(SafeFileHandle hFile, out uint lpErrors, out COMSTAT lpStat);

    private const uint GENERIC_READ = 0x80000000;
    private const uint GENERIC_WRITE = 0x40000000;
    private const uint OPEN_EXISTING = 3;
    private const uint FILE_ATTRIBUTE_NORMAL = 0x80;
    private const uint PURGE_TXABORT = 0x0001;
    private const uint PURGE_RXABORT = 0x0002;
    private const uint PURGE_TXCLEAR = 0x0004;
    private const uint PURGE_RXCLEAR = 0x0008;

    [StructLayout(LayoutKind.Sequential)]
    private struct DCB
    {
        public uint DCBlength;
        public uint BaudRate;
        public uint Flags;
        public ushort wReserved;
        public ushort XonLim;
        public ushort XoffLim;
        public byte ByteSize;
        public byte Parity;
        public byte StopBits;
        public byte XonChar;
        public byte XoffChar;
        public byte ErrorChar;
        public byte EofChar;
        public byte EvtChar;
        public ushort wReserved1;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct COMMTIMEOUTS
    {
        public uint ReadIntervalTimeout;
        public uint ReadTotalTimeoutMultiplier;
        public uint ReadTotalTimeoutConstant;
        public uint WriteTotalTimeoutMultiplier;
        public uint WriteTotalTimeoutConstant;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct COMSTAT
    {
        public uint Flags;
        public uint cbInQue;
        public uint cbOutQue;
    }

    public bool IsOpen => _handle != null && !_handle.IsInvalid && !_handle.IsClosed;

    public bool Open(int port, int baudRate = 115200)
    {
        try
        {
            Close();

            string portName = $"\\\\.\\COM{port}";
            _handle = CreateFile(portName, GENERIC_READ | GENERIC_WRITE, 0, IntPtr.Zero,
                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, IntPtr.Zero);

            if (_handle.IsInvalid)
                return false;

            // 设置缓冲区
            if (!SetupComm(_handle, 8192, 8192))
            {
                Close();
                return false;
            }

            // 设置超时 - 与 C++ 完全一致
            var timeouts = new COMMTIMEOUTS
            {
                ReadIntervalTimeout = 0xFFFFFFFF,
                ReadTotalTimeoutMultiplier = 0,
                ReadTotalTimeoutConstant = 0,
                WriteTotalTimeoutMultiplier = 0,
                WriteTotalTimeoutConstant = 2000
            };
            if (!SetCommTimeouts(_handle, ref timeouts))
            {
                Close();
                return false;
            }

            // 清空缓冲区
            PurgeComm(_handle, PURGE_TXABORT | PURGE_RXABORT | PURGE_TXCLEAR | PURGE_RXCLEAR);

            // 设置串口参数
            var dcb = new DCB { DCBlength = (uint)Marshal.SizeOf<DCB>() };
            if (!GetCommState(_handle, ref dcb))
            {
                Close();
                return false;
            }

            dcb.BaudRate = (uint)baudRate;
            dcb.ByteSize = 8;
            dcb.Parity = 0;   // NOPARITY
            dcb.StopBits = 0; // ONESTOPBIT
            // Flags: 不设置 DTR/RTS (保持默认低电平)

            if (!SetCommState(_handle, ref dcb))
            {
                Close();
                return false;
            }

            _stream = new FileStream(_handle, FileAccess.ReadWrite, 1, false);
            return true;
        }
        catch
        {
            Close();
            return false;
        }
    }

    public void Close()
    {
        lock (_lock)
        {
            _stream?.Dispose();
            _stream = null;
            _handle?.Dispose();
            _handle = null;
        }
    }

    public int Read(byte[] buffer, int bufferLen, int timeoutMs = 20)
    {
        if (!IsOpen || buffer == null || bufferLen <= 0 || _handle == null)
            return 0;

        try
        {
            lock (_lock)
            {
                if (!IsOpen || _stream == null) return 0;

                // 检查可读字节数
                if (!ClearCommError(_handle, out _, out var stat))
                    return 0;

                if (stat.cbInQue == 0)
                    return 0;

                int bytesToRead = Math.Min(bufferLen, (int)stat.cbInQue);
                return _stream.Read(buffer, 0, bytesToRead);
            }
        }
        catch { return 0; }
    }

    public int Write(string data)
    {
        if (!IsOpen || string.IsNullOrEmpty(data))
            return 0;

        try
        {
            lock (_lock)
            {
                if (!IsOpen || _stream == null) return 0;
                byte[] bytes = System.Text.Encoding.ASCII.GetBytes(data);
                _stream.Write(bytes, 0, bytes.Length);
                _stream.Flush();
                return bytes.Length;
            }
        }
        catch { return 0; }
    }

    public int Write(byte[] buffer, int length)
    {
        if (!IsOpen || buffer == null || length <= 0)
            return 0;

        try
        {
            lock (_lock)
            {
                if (!IsOpen || _stream == null) return 0;
                _stream.Write(buffer, 0, length);
                _stream.Flush();
                return length;
            }
        }
        catch { return 0; }
    }

    public int WriteHex(string hexString)
    {
        if (string.IsNullOrEmpty(hexString) || hexString.Length % 2 != 0)
            return 0;

        try
        {
            byte[] buffer = new byte[hexString.Length / 2];
            for (int i = 0; i < hexString.Length; i += 2)
                buffer[i / 2] = Convert.ToByte(hexString.Substring(i, 2), 16);
            return Write(buffer, buffer.Length);
        }
        catch { return 0; }
    }

    public void Dispose()
    {
        if (!_disposed)
        {
            Close();
            _disposed = true;
        }
    }
}
