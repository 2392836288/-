using System;
using System.Collections.Generic;
using AimbotLib.Interfaces;
using AimbotLib.Models;

namespace AimbotLib;

/// <summary>
/// 瞄准管道，协调所有算法组件
/// 处理流程: 目标选择 → 偏移计算 → 有效范围检查 → PID控制 → 移动限制
/// </summary>
public class AimPipeline
{
    private readonly Algorithm _algorithmX;
    private readonly Algorithm _algorithmY;
    private readonly TargetSelector _targetSelector;
    private readonly IMouseMover? _mouseMover;

    public AimPipeline(IMouseMover? mover = null)
    {
        _algorithmX = new Algorithm();
        _algorithmY = new Algorithm();
        _targetSelector = new TargetSelector();
        _mouseMover = mover;
    }

    /// <summary>
    /// 处理瞄准逻辑
    /// </summary>
    /// <param name="boxes">所有目标边界框</param>
    /// <param name="indices">有效目标索引列表</param>
    /// <param name="classes">目标类别列表（未使用，保留兼容性）</param>
    /// <param name="point">屏幕坐标信息</param>
    /// <param name="config">瞄准配置</param>
    /// <param name="useClassFilter">未使用，保留兼容性</param>
    /// <param name="lockY">是否锁定Y轴（false时不移动Y轴，用于压枪）</param>
    /// <returns>瞄准结果</returns>
    public AimResult Process(
        List<TargetBox> boxes,
        List<int> indices,
        List<int>? classes,
        ScreenPoint point,
        AimConfig config,
        bool useClassFilter = false,
        bool lockY = true)
    {
        // 1. 目标选择（选择距离屏幕中心最近的目标）
        if (indices.Count == 0) return AimResult.NoMove();

        var target = _targetSelector.SelectTarget(boxes, indices, point);
        if (target == null) return AimResult.NoMove();

        var targetBox = target.Value;

        // 2. 偏移位置计算
        float targetY = targetBox.Y;
        if (config.Location > 0)
        {
            targetY = TargetSelector.ApplyLocationOffset(targetBox, config.Location);
        }

        // 3. 计算距离
        float x = (point.OriginX + targetBox.X) - point.CenterX;
        float y = (point.OriginY + targetY) - point.CenterY;

        // 4. 有效范围检查（使用画面百分比）
        float effectiveRangeX = point.CenterX * 2 * config.EffectiveRangePercent / 100f;
        float effectiveRangeY = point.CenterY * 2 * config.EffectiveRangePercent / 100f;
        if (Math.Abs(x) > effectiveRangeX * 0.5f || 
            (lockY && Math.Abs(y) > effectiveRangeY * 0.5f))
        {
            return AimResult.NoMove();
        }

        // 5. PID控制（使用自适应PID + 速度补偿）
        if (config.PidEnabled)
        {
            if (config.AdaptiveStrength > 0 || config.VelocityGain > 0)
            {
                // 使用自适应PID + 速度前馈
                _algorithmX.AdaptivePidWithVelocity(ref x, config.P_X, config.I_X, config.D_X, 
                    config.AdaptiveStrength, config.VelocityGain);
                if (lockY)
                {
                    _algorithmY.AdaptivePidWithVelocity(ref y, config.P_Y, config.I_Y, config.D_Y,
                        config.AdaptiveStrength, config.VelocityGain);
                }
            }
            else
            {
                // 使用标准PID
                _algorithmX.PidControl(ref x, config.P_X, config.I_X, config.D_X);
                if (lockY)
                {
                    _algorithmY.PidControl(ref y, config.P_Y, config.I_Y, config.D_Y);
                }
            }
        }

        // 5.5 锁死逻辑：当非常接近目标时，使用更大的移动速度锁死目标
        // 使用平滑过渡避免震荡：距离越近，倍率越高，线性插值
        bool isLockOn = false;
        if (config.LockOnEnabled && config.LockOnDistance > 0)
        {
            float distance = (float)Math.Sqrt(x * x + (lockY ? y * y : 0));
            if (distance < config.LockOnDistance && distance > 0.1f)
            {
                // 平滑过渡：距离从 LockOnDistance 到 0，倍率从 1.0 到 LockOnMultiplier
                // t = 1 - (distance / LockOnDistance)，距离越近 t 越大
                float t = 1f - (distance / config.LockOnDistance);
                float smoothMultiplier = 1f + (config.LockOnMultiplier - 1f) * t;
                
                x *= smoothMultiplier;
                if (lockY) y *= smoothMultiplier;
                isLockOn = true;
            }
        }

        // 6. 限制移动（锁死模式下跳过限制，允许更大移动量）
        if (config.MaxPixels > 0 && !isLockOn)
        {
            _algorithmX.MaxMovePixel(ref x, config.MaxPixels);
            if (lockY)
            {
                _algorithmY.MaxMovePixel(ref y, config.MaxPixels);
            }
        }

        // 7. 防抖过滤
        if (config.DebounceEnabled && config.DebounceSize > 0)
        {
            bool xInDeadzone = Math.Abs(x) < config.DebounceSize;
            bool yInDeadzone = !lockY || Math.Abs(y) < config.DebounceSize;
            if (xInDeadzone && yInDeadzone)
            {
                return AimResult.NoMove();
            }
        }

        // 8. 计算移动量（根据亚像素开关决定是否使用累积）
        int moveX, moveY;
        if (config.SubPixelEnabled)
        {
            // 亚像素累积处理 - 精确到点
            moveX = _algorithmX.AccumulateSubPixel(x);
            moveY = lockY ? _algorithmY.AccumulateSubPixel(y) : 0;
        }
        else
        {
            // 直接取整
            moveX = (int)Math.Round(x);
            moveY = lockY ? (int)Math.Round(y) : 0;
        }
        
        // 如果没有移动量，跳过
        if (moveX == 0 && moveY == 0)
        {
            return AimResult.NoMove();
        }

        _mouseMover?.Move(moveX, moveY);

        return AimResult.Move(moveX, moveY);
    }

    /// <summary>
    /// 重置算法状态
    /// </summary>
    public void Reset()
    {
        _algorithmX.Reset();
        _algorithmY.Reset();
    }
}
