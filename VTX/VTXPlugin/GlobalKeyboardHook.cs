using System.Runtime.InteropServices;

namespace VTXPlugin;

/// <summary>
/// 全局键盘钩子：DEL 热键与鼠标键位轮询
/// </summary>
public class GlobalKeyboardHook : IDisposable
{
    private delegate IntPtr LowLevelKeyboardProc(int nCode, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll")] private static extern IntPtr SetWindowsHookEx(int id, LowLevelKeyboardProc fn, IntPtr hMod, uint threadId);
    [DllImport("user32.dll")] private static extern bool UnhookWindowsHookEx(IntPtr hhk);
    [DllImport("user32.dll")] private static extern IntPtr CallNextHookEx(IntPtr hhk, int nCode, IntPtr wParam, IntPtr lParam);
    [DllImport("kernel32.dll")] private static extern IntPtr GetModuleHandle(string? name);
    [DllImport("user32.dll")] private static extern short GetAsyncKeyState(int vKey);

    private const int WH_KEYBOARD_LL = 13;
    private const int WM_KEYDOWN = 0x0100;
    private const int VK_DELETE = 0x2E;
    private const int VK_SHIFT = 0x10;

    private IntPtr _hookId = IntPtr.Zero;
    private readonly LowLevelKeyboardProc _proc;
    private bool _isHooked;

    public event Action? OnDeleteKeyPressed;

    public GlobalKeyboardHook() => _proc = HookCallback;

    public void Start()
    {
        if (_isHooked) return;
        using var proc = System.Diagnostics.Process.GetCurrentProcess();
        using var mod = proc.MainModule;
        _hookId = SetWindowsHookEx(WH_KEYBOARD_LL, _proc, GetModuleHandle(mod?.ModuleName), 0);
        _isHooked = _hookId != IntPtr.Zero;
    }

    public void Stop()
    {
        if (!_isHooked) return;
        UnhookWindowsHookEx(_hookId);
        _hookId = IntPtr.Zero;
        _isHooked = false;
    }

    private IntPtr HookCallback(int nCode, IntPtr wParam, IntPtr lParam)
    {
        if (nCode >= 0 && wParam == (IntPtr)WM_KEYDOWN)
        {
            if (Marshal.ReadInt32(lParam) == VK_DELETE)
                OnDeleteKeyPressed?.Invoke();
        }
        return CallNextHookEx(_hookId, nCode, wParam, lParam);
    }

    /// <summary>
    /// 检测鼠标按键是否按下（1=左键 2=右键 3=中键 4=侧键1 5=侧键2）
    /// </summary>
    public static bool IsMouseButtonDown(int button)
    {
        int vk = button switch { 1 => 0x01, 2 => 0x02, 3 => 0x04, 4 => 0x05, 5 => 0x06, _ => 0 };
        return vk != 0 && (GetAsyncKeyState(vk) & 0x8000) != 0;
    }

    public static bool IsShiftDown() => (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;

    public void Dispose() => Stop();
}
