using System;

namespace VTXLib.Algorithm;

/// <summary>
/// 算法类，包含自适应PID控制、速度补偿、移动限制等核心算法
/// </summary>
public class Algorithm
{
    // PID状态
    private float _deviation = 0;
    private float _lastDeviation = 0;
    private float _targetAmount = 0;
    private float _P = 0;
    private float _I = 0;
    private float _D = 0;

    // 亚像素累积
    private float _subPixelAccumulator = 0;

    // 速度估计
    private float _lastInput = 0;
    private float _velocity = 0;
    private const float VelocitySmoothing = 0.3f;

    /// <summary>标准PID控制</summary>
    public void PidControl(ref float input, float kp, float ki, float kd)
    {
        _deviation = input - _targetAmount;
        _P = _deviation * kp;
        _I = (_I + _deviation) * ki;
        _D = (_deviation - _lastDeviation) * kd;
        _I = Math.Clamp(_I, -50f, 50f);
        input = _P + _I + _D;
        _lastDeviation = _deviation;
    }

    /// <summary>
    /// 带速度前馈的自适应PID控制
    /// 误差大时激进追踪，误差小时平滑收敛
    /// </summary>
    public void AdaptivePidWithVelocity(ref float input, float kp, float ki, float kd,
        float adaptiveStrength = 0.5f, float velocityGain = 0.5f)
    {
        float currentVelocity = input - _lastInput;
        _velocity = VelocitySmoothing * currentVelocity + (1 - VelocitySmoothing) * _velocity;
        _lastInput = input;

        float absError = Math.Abs(input);
        float errorNorm = absError / 100f;
        float adaptiveFactor = 1f + adaptiveStrength * (float)(2.0 / (1.0 + Math.Exp(-errorNorm * 3)) - 1);
        // 限幅：误差大时最多提升150%，误差小时降到30%防过冲
        adaptiveFactor = Math.Clamp(adaptiveFactor, 0.3f, 2.5f);

        float adaptiveKp = kp * adaptiveFactor;
        float adaptiveKd = kd * (2f - adaptiveFactor);

        _deviation = input - _targetAmount;
        _P = _deviation * adaptiveKp;
        _I = (_I + _deviation) * ki;
        _D = (_deviation - _lastDeviation) * adaptiveKd;
        _I = Math.Clamp(_I, -50f, 50f);

        // 速度前馈限幅
        float velocityComp = Math.Clamp(_velocity * velocityGain, -20f, 20f);
        input = _P + _I + _D + velocityComp;
        _lastDeviation = _deviation;
    }

    /// <summary>最大移动像素限制</summary>
    public void MaxMovePixel(ref float input, int max)
    {
        if (Math.Abs(input) > max)
            input = input > 0 ? max : -max;
    }

    /// <summary>亚像素累积处理</summary>
    public int AccumulateSubPixel(float input)
    {
        _subPixelAccumulator += input;
        int move = (int)_subPixelAccumulator;
        _subPixelAccumulator -= move;
        return move;
    }

    /// <summary>重置算法状态</summary>
    public void Reset()
    {
        _deviation = 0;
        _lastDeviation = 0;
        _P = 0;
        _I = 0;
        _D = 0;
        _subPixelAccumulator = 0;
        _lastInput = 0;
        _velocity = 0;
    }
}
