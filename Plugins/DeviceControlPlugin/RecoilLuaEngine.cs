using MoonSharp.Interpreter;
using System;
using System.IO;

namespace DeviceControlPlugin;

/// <summary>
/// Lua 压枪脚本引擎 (使用 MoonSharp - 纯C#实现)
/// 提供给 Lua 脚本的 API：
/// - move(x, y): 移动鼠标
/// - sleep(ms): 延迟（非阻塞，设置下次执行时间）
/// - isButtonDown(button): 检查按键是否按下 (1=左键, 2=右键, 3=中键, 4=侧键1, 5=侧键2)
/// - getElapsedTime(): 获取按键按下后经过的时间(毫秒)
/// - getShotCount(): 获取当前射击次数（基于时间估算）
/// - log(msg): 输出日志
/// 
/// 脚本变量：
/// - recoil_speed: 基础下拉速度（从UI读取）
/// - shot_interval: 射击间隔(毫秒)
/// </summary>
public class RecoilLuaEngine : IDisposable
{
    private Script? _lua;
    private string _currentScript = "";
    private string _currentScriptPath = "";
    private bool _isRunning;
    private DateTime _buttonDownTime;
    private DateTime _nextExecuteTime;
    private int _shotCount;
    private float _pendingMoveX;
    private float _pendingMoveY;
    
    // 外部依赖
    private Action<int, int>? _moveAction;
    private Func<int, bool>? _isButtonDownFunc;
    private Action<string>? _logAction;
    
    // 配置
    public float RecoilSpeed { get; set; } = 1.0f;
    public int ShotInterval { get; set; } = 100; // 射击间隔(毫秒)
    
    public bool IsScriptLoaded => !string.IsNullOrEmpty(_currentScript);
    public string CurrentScriptName => Path.GetFileNameWithoutExtension(_currentScriptPath);
    public string LastError { get; private set; } = "";

    public void Initialize(Action<int, int> moveAction, Func<int, bool> isButtonDownFunc, Action<string>? logAction = null)
    {
        _moveAction = moveAction;
        _isButtonDownFunc = isButtonDownFunc;
        _logAction = logAction;
    }

    /// <summary>
    /// 加载 Lua 脚本
    /// </summary>
    public bool LoadScript(string scriptPath)
    {
        try
        {
            if (!File.Exists(scriptPath))
            {
                LastError = $"脚本文件不存在: {scriptPath}";
                return false;
            }

            var scriptContent = File.ReadAllText(scriptPath);
            return LoadScriptContent(scriptContent, scriptPath);
        }
        catch (Exception ex)
        {
            LastError = $"加载脚本失败: {ex.Message}";
            return false;
        }
    }

    /// <summary>
    /// 加载脚本内容
    /// </summary>
    public bool LoadScriptContent(string scriptContent, string scriptPath = "")
    {
        try
        {
            // 创建新的 Lua 脚本实例
            _lua = new Script();
            
            // 注册 API 函数
            RegisterApiFunctions();
            
            // 设置全局变量
            _lua.Globals["recoil_speed"] = RecoilSpeed;
            _lua.Globals["shot_interval"] = ShotInterval;
            
            // 执行脚本（定义函数）
            _lua.DoString(scriptContent);
            
            _currentScript = scriptContent;
            _currentScriptPath = scriptPath;
            LastError = "";
            
            _logAction?.Invoke($"Lua 脚本已加载: {Path.GetFileName(scriptPath)}");
            return true;
        }
        catch (SyntaxErrorException ex)
        {
            LastError = $"脚本语法错误: {ex.Message}";
            _lua = null;
            _currentScript = "";
            return false;
        }
        catch (Exception ex)
        {
            LastError = $"脚本错误: {ex.Message}";
            _lua = null;
            _currentScript = "";
            return false;
        }
    }

    /// <summary>
    /// 卸载脚本
    /// </summary>
    public void UnloadScript()
    {
        _lua = null;
        _currentScript = "";
        _currentScriptPath = "";
        _isRunning = false;
        LastError = "";
    }

    /// <summary>
    /// 开始执行（按键按下时调用）
    /// </summary>
    public void Start()
    {
        if (_lua == null || _isRunning) return;
        
        _isRunning = true;
        _buttonDownTime = DateTime.Now;
        _nextExecuteTime = DateTime.Now;
        _shotCount = 0;
        _pendingMoveX = 0;
        _pendingMoveY = 0;
        
        // 更新全局变量
        _lua.Globals["recoil_speed"] = RecoilSpeed;
        _lua.Globals["shot_interval"] = ShotInterval;
        
        // 调用 on_start 函数（如果存在）
        TryCallFunction("on_start");
    }

    /// <summary>
    /// 停止执行（按键释放时调用）
    /// </summary>
    public void Stop()
    {
        if (!_isRunning) return;
        
        _isRunning = false;
        
        // 调用 on_stop 函数（如果存在）
        TryCallFunction("on_stop");
    }

    /// <summary>
    /// 每帧更新（在 OnDetections 中调用）
    /// </summary>
    public void Update()
    {
        if (_lua == null || !_isRunning) return;
        
        var now = DateTime.Now;
        
        // 检查是否到达执行时间
        if (now < _nextExecuteTime) return;
        
        // 更新射击次数
        var elapsed = (now - _buttonDownTime).TotalMilliseconds;
        _shotCount = ShotInterval > 0 ? (int)(elapsed / ShotInterval) : 0;
        
        // 重置待移动量
        _pendingMoveX = 0;
        _pendingMoveY = 0;
        
        try
        {
            // 调用 on_update 函数
            TryCallFunction("on_update");
            
            // 执行累积的移动
            if (_pendingMoveX != 0 || _pendingMoveY != 0)
            {
                int moveX = (int)Math.Round(_pendingMoveX);
                int moveY = (int)Math.Round(_pendingMoveY);
                if (moveX != 0 || moveY != 0)
                {
                    _moveAction?.Invoke(moveX, moveY);
                }
            }
        }
        catch (Exception ex)
        {
            LastError = $"脚本执行错误: {ex.Message}";
            _logAction?.Invoke($"[Lua Error] {ex.Message}");
        }
    }

    private void RegisterApiFunctions()
    {
        if (_lua == null) return;
        
        // move(x, y) - 移动鼠标（累积到帧结束时执行）
        _lua.Globals["move"] = (Action<double, double>)LuaMove;
        
        // sleep(ms) - 设置下次执行延迟
        _lua.Globals["sleep"] = (Action<int>)LuaSleep;
        
        // isButtonDown(button) - 检查按键状态
        _lua.Globals["isButtonDown"] = (Func<int, bool>)LuaIsButtonDown;
        
        // getElapsedTime() - 获取经过时间
        _lua.Globals["getElapsedTime"] = (Func<double>)LuaGetElapsedTime;
        
        // getShotCount() - 获取射击次数
        _lua.Globals["getShotCount"] = (Func<int>)LuaGetShotCount;
        
        // log(msg) - 输出日志
        _lua.Globals["log"] = (Action<string>)LuaLog;
    }

    #region Lua API Functions
    
    private void LuaMove(double x, double y)
    {
        _pendingMoveX += (float)x;
        _pendingMoveY += (float)y;
    }

    private void LuaSleep(int ms)
    {
        _nextExecuteTime = DateTime.Now.AddMilliseconds(ms);
    }

    private bool LuaIsButtonDown(int button)
    {
        return _isButtonDownFunc?.Invoke(button) ?? false;
    }

    private double LuaGetElapsedTime()
    {
        return (DateTime.Now - _buttonDownTime).TotalMilliseconds;
    }

    private int LuaGetShotCount()
    {
        return _shotCount;
    }

    private void LuaLog(string msg)
    {
        _logAction?.Invoke($"[Lua] {msg}");
    }
    
    #endregion

    private void TryCallFunction(string funcName)
    {
        if (_lua == null) return;
        
        try
        {
            var func = _lua.Globals.Get(funcName);
            if (func.Type == DataType.Function)
            {
                _lua.Call(func);
            }
        }
        catch
        {
            // 函数不存在或执行失败，忽略
        }
    }

    public void Dispose()
    {
        _lua = null;
    }
}
