using System.Runtime.InteropServices;

namespace DeviceControlPlugin;

public static class MoBoxDevice
{
    private static IntPtr _dllHandle = IntPtr.Zero;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int OpenDeviceDelegate([MarshalAs(UnmanagedType.LPStr)] string comPort);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void SetScreenScaleDelegate(int width, int height);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void EnableAccurateDelayDelegate();
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void CloseDeviceDelegate();
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void MoveRDelegate(int x, int y);

    private static OpenDeviceDelegate? _openDevice;
    private static SetScreenScaleDelegate? _setScreenScale;
    private static EnableAccurateDelayDelegate? _enableAccurateDelay;
    private static CloseDeviceDelegate? _closeDevice;
    private static MoveRDelegate? _moveR;

    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr LoadLibrary(string lpFileName);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern IntPtr GetProcAddress(IntPtr hModule, string lpProcName);
    [DllImport("kernel32.dll", SetLastError = true)]
    private static extern bool FreeLibrary(IntPtr hModule);
    [DllImport("user32.dll")]
    private static extern int GetSystemMetrics(int nIndex);

    private const int SM_CXSCREEN = 0;
    private const int SM_CYSCREEN = 1;

    public static bool Init(int com)
    {
        try
        {
            _dllHandle = LoadLibrary("ddll64.dll");
            if (_dllHandle == IntPtr.Zero) return false;

            IntPtr openDevicePtr = GetProcAddress(_dllHandle, "OpenDevice");
            IntPtr setScreenScalePtr = GetProcAddress(_dllHandle, "SetScreenScale");
            IntPtr enableAccurateDelayPtr = GetProcAddress(_dllHandle, "EnableAccurateDelay");
            IntPtr closeDevicePtr = GetProcAddress(_dllHandle, "Close");
            IntPtr moveRPtr = GetProcAddress(_dllHandle, "MoveR");

            if (openDevicePtr == IntPtr.Zero || setScreenScalePtr == IntPtr.Zero ||
                enableAccurateDelayPtr == IntPtr.Zero || closeDevicePtr == IntPtr.Zero ||
                moveRPtr == IntPtr.Zero) return false;

            _openDevice = Marshal.GetDelegateForFunctionPointer<OpenDeviceDelegate>(openDevicePtr);
            _setScreenScale = Marshal.GetDelegateForFunctionPointer<SetScreenScaleDelegate>(setScreenScalePtr);
            _enableAccurateDelay = Marshal.GetDelegateForFunctionPointer<EnableAccurateDelayDelegate>(enableAccurateDelayPtr);
            _closeDevice = Marshal.GetDelegateForFunctionPointer<CloseDeviceDelegate>(closeDevicePtr);
            _moveR = Marshal.GetDelegateForFunctionPointer<MoveRDelegate>(moveRPtr);

            if (_openDevice($"COM{com}") == 0) return false;
            _setScreenScale(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
            _enableAccurateDelay();
            return true;
        }
        catch { return false; }
    }

    public static void Move(int x, int y) => _moveR?.Invoke(x, y);

    public static void Close()
    {
        _closeDevice?.Invoke();
        if (_dllHandle != IntPtr.Zero)
        {
            FreeLibrary(_dllHandle);
            _dllHandle = IntPtr.Zero;
        }
    }
}
