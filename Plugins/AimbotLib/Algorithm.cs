using System;

namespace AimbotLib;

/// <summary>
/// 算法类，包含自适应PID控制、速度补偿、移动限制等核心算法
/// </summary>
public class Algorithm
{
    // PID状态
    private float _deviation = 0;
    private float _lastDeviation = 0;
    private float _targetAmount = 0;  // 目标量，固定为0
    private float _P = 0;
    private float _I = 0;
    private float _D = 0;
    
    // 亚像素累积（用于精确模式）
    private float _subPixelAccumulator = 0;
    
    // 速度估计（用于前馈补偿）
    private float _lastInput = 0;
    private float _velocity = 0;
    private const float VelocitySmoothing = 0.3f; // 速度平滑系数

    /// <summary>
    /// PID控制算法
    /// </summary>
    public void PidControl(ref float input, float kp, float ki, float kd)
    {
        _deviation = input - _targetAmount;
        _P = _deviation * kp;
        _I = (_I + _deviation) * ki;
        _D = (_deviation - _lastDeviation) * kd;
        
        // 积分限幅，防止积分饱和
        _I = Math.Clamp(_I, -50f, 50f);
        
        input = _P + _I + _D;
        _lastDeviation = _deviation;
    }

    /// <summary>
    /// 自适应PID控制 - 根据误差大小动态调整参数
    /// 误差大时激进追踪，误差小时平滑收敛
    /// </summary>
    public void AdaptivePidControl(ref float input, float kp, float ki, float kd, float adaptiveStrength = 0.5f)
    {
        float absError = Math.Abs(input);
        
        // 自适应系数：误差越大，P越大；误差越小，P越小
        // 使用 sigmoid 函数平滑过渡
        float errorNorm = absError / 100f; // 归一化误差
        float adaptiveFactor = 1f + adaptiveStrength * (float)(2.0 / (1.0 + Math.Exp(-errorNorm * 3)) - 1);
        
        // 动态调整 P 值
        float adaptiveKp = kp * adaptiveFactor;
        
        // 误差小时增加 D 值防止震荡
        float adaptiveKd = kd * (2f - adaptiveFactor);
        
        _deviation = input - _targetAmount;
        _P = _deviation * adaptiveKp;
        _I = (_I + _deviation) * ki;
        _D = (_deviation - _lastDeviation) * adaptiveKd;
        
        _I = Math.Clamp(_I, -50f, 50f);
        
        input = _P + _I + _D;
        _lastDeviation = _deviation;
    }

    /// <summary>
    /// 带速度前馈的自适应PID控制
    /// 预测目标移动方向并提前补偿
    /// </summary>
    public void AdaptivePidWithVelocity(ref float input, float kp, float ki, float kd, 
        float adaptiveStrength = 0.5f, float velocityGain = 0.5f)
    {
        // 估计目标速度（使用指数平滑）
        float currentVelocity = input - _lastInput;
        _velocity = VelocitySmoothing * currentVelocity + (1 - VelocitySmoothing) * _velocity;
        _lastInput = input;
        
        float absError = Math.Abs(input);
        
        // 自适应系数
        float errorNorm = absError / 100f;
        float adaptiveFactor = 1f + adaptiveStrength * (float)(2.0 / (1.0 + Math.Exp(-errorNorm * 3)) - 1);
        
        float adaptiveKp = kp * adaptiveFactor;
        float adaptiveKd = kd * (2f - adaptiveFactor);
        
        _deviation = input - _targetAmount;
        _P = _deviation * adaptiveKp;
        _I = (_I + _deviation) * ki;
        _D = (_deviation - _lastDeviation) * adaptiveKd;
        
        _I = Math.Clamp(_I, -50f, 50f);
        
        // 速度前馈补偿：预测目标下一帧位置
        float velocityCompensation = _velocity * velocityGain;
        
        input = _P + _I + _D + velocityCompensation;
        _lastDeviation = _deviation;
    }

    /// <summary>
    /// 最大移动像素限制
    /// </summary>
    public void MaxMovePixel(ref float input, int max)
    {
        if (Math.Abs(input) > max)
        {
            input = input > 0 ? max : -max;
        }
    }

    /// <summary>
    /// 亚像素累积处理 - 将小数部分累积，达到1像素时才输出
    /// </summary>
    public int AccumulateSubPixel(float input)
    {
        _subPixelAccumulator += input;
        int move = (int)_subPixelAccumulator;
        _subPixelAccumulator -= move;
        return move;
    }

    /// <summary>
    /// 重置算法状态
    /// </summary>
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
