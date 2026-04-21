using System;
using System.Collections.Generic;
using VTXLib.Algorithm;
using VTXLib.Models;

namespace VTXLib;

/// <summary>
/// 瞄准管道：目标选择 → 偏移计算 → 有效范围检查 → PID控制 → 移动限制 → 亚像素 → 输出
/// </summary>
public class AimPipeline
{
    private readonly Algorithm.Algorithm _algorithmX;
    private readonly Algorithm.Algorithm _algorithmY;
    private readonly TargetSelector _targetSelector;
    private readonly Tracker _tracker;

    // 粘性锁定（KalmanTrackEnabled=false 时使用）
    private TargetBox? _lockedTarget = null;
    private float _lockedTargetDist = float.MaxValue;

    // 动态范围：同一目标稳定若干帧后收紧 FOV 百分比
    private int _dynStableFrames;
    private float _dynLastCx, _dynLastCy;
    private int _dynLastClassId = int.MinValue;

    public AimPipeline()
    {
        _algorithmX = new Algorithm.Algorithm();
        _algorithmY = new Algorithm.Algorithm();
        _targetSelector = new TargetSelector();
        _tracker = new Tracker();
    }

    /// <summary>
    /// 每帧调用：输入检测框，输出鼠标移动量
    /// </summary>
    /// <param name="boxes">目标框列表</param>
    /// <param name="indices">有效索引</param>
    /// <param name="centerX">屏幕中心X</param>
    /// <param name="centerY">屏幕中心Y</param>
    /// <param name="config">瞄准配置</param>
    /// <param name="lockY">是否锁定Y轴（false=压枪模式）</param>
    public AimResult Process(
        List<TargetBox> boxes,
        List<int> indices,
        float centerX, float centerY,
        AimConfig config,
        bool lockY = true)
    {
        if (indices.Count == 0)
        {
            _lockedTarget = null;
            _dynStableFrames = 0;
            _dynLastClassId = int.MinValue;
            return AimResult.NoMove();
        }

        // 1. 目标选择
        float targetX, targetY_raw;
        if (config.KalmanTrackEnabled)
        {
            // 同步 Tracker 参数
            _tracker.MaxAge = config.KalmanMaxLostFrames;
            _tracker.MinHits = config.KalmanMinHits;
            _tracker.MatchThreshold = config.KalmanMatchThresholdPx;
            // 同步卡尔曼噪声参数
            _tracker.SetKalmanNoise(config.KalmanProcessNoiseQ, config.KalmanMeasurementNoiseR);

            var tracked = _tracker.Update(boxes);
            if (tracked.Count == 0) return AimResult.NoMove();

            // 选距离屏幕中心最近的稳定目标
            var best = tracked[0];
            float bestDist = float.MaxValue;
            foreach (var t in tracked)
            {
                float dx = t.X - centerX, dy = t.Y - centerY;
                float d = dx * dx + dy * dy;
                if (d < bestDist) { bestDist = d; best = t; }
            }
            // 速度预测补偿（提前量）
            float lead = config.KalmanVelocityLeadFrames;
            targetX = best.X + best.Vx * lead;
            targetY_raw = best.Y + best.Vy * lead;
        }
        else
        {
            // 粘性锁定
            var target = SelectWithStickiness(boxes, indices, centerX, centerY, config.TargetStickiness);
            if (target == null) return AimResult.NoMove();
            targetX = target.Value.X;
            targetY_raw = target.Value.Y;
        }

        // 构造虚拟 box 用于 Location 偏移计算（卡尔曼轨迹模式下用最近检测框尺寸）
        TargetBox box;
        if (config.KalmanTrackEnabled)
        {
            // 找最近的检测框作为尺寸参考
            int nearestDet = indices[0];
            float nearestD = float.MaxValue;
            foreach (int idx in indices)
            {
                float dx = boxes[idx].X - targetX, dy = boxes[idx].Y - targetY_raw;
                float d = dx * dx + dy * dy;
                if (d < nearestD) { nearestD = d; nearestDet = idx; }
            }
            box = new TargetBox(targetX, targetY_raw, boxes[nearestDet].Width, boxes[nearestDet].Height, boxes[nearestDet].ClassId);
        }
        else
        {
            // 粘性模式已经返回了 TargetBox，这里重新找一下
            int nearestDet = indices[0];
            float nearestD = float.MaxValue;
            foreach (int idx in indices)
            {
                float dx = boxes[idx].X - centerX, dy = boxes[idx].Y - centerY;
                float d = dx * dx + dy * dy;
                if (d < nearestD) { nearestD = d; nearestDet = idx; }
            }
            box = boxes[nearestDet];
        }

        UpdateDynamicFovStable(box);

        // 2. Y轴偏移
        float targetY = box.Y;
        if (config.Location > 0)
            targetY = TargetSelector.ApplyLocationOffset(box, config.Location);

        // 3. 计算误差
        float x = box.X - centerX;
        float y = targetY - centerY;

        // 4. 有效范围检查（画面百分比；开启动态范围时随锁定稳定度在最大/最小间切换）
        int effXp = config.DynamicRangeEnabled
            ? (_dynStableFrames >= 5 ? config.DynamicRangeMinXPercent : config.DynamicRangeMaxXPercent)
            : config.AimRangePercent;
        int effYp = config.DynamicRangeEnabled
            ? (_dynStableFrames >= 5 ? config.DynamicRangeMinYPercent : config.DynamicRangeMaxYPercent)
            : config.AimRangePercent;
        effXp = Math.Clamp(effXp, 1, 100);
        effYp = Math.Clamp(effYp, 1, 100);
        float halfRangeX = centerX * 2 * effXp / 100f * 0.5f;
        float halfRangeY = centerY * 2 * effYp / 100f * 0.5f;
        if (Math.Abs(x) > halfRangeX || (lockY && Math.Abs(y) > halfRangeY))
            return AimResult.NoMove();

        // 5. PID 控制
        if (config.PidEnabled)
        {
            if (config.AdaptiveStrength > 0 || config.VelocityGain > 0)
            {
                _algorithmX.AdaptivePidWithVelocity(ref x, config.P_X, config.I_X, config.D_X,
                    config.AdaptiveStrength, config.VelocityGain);
                if (lockY)
                    _algorithmY.AdaptivePidWithVelocity(ref y, config.P_Y, config.I_Y, config.D_Y,
                        config.AdaptiveStrength, config.VelocityGain);
            }
            else
            {
                _algorithmX.PidControl(ref x, config.P_X, config.I_X, config.D_X);
                if (lockY)
                    _algorithmY.PidControl(ref y, config.P_Y, config.I_Y, config.D_Y);
            }
        }

        // 6. LockOn 锁死（接近目标时加速）
        bool isLockOn = false;
        if (config.LockOnEnabled && config.LockOnDistance > 0)
        {
            float dist = (float)Math.Sqrt(x * x + (lockY ? y * y : 0));
            if (dist < config.LockOnDistance && dist > 0.1f)
            {
                float t = 1f - dist / config.LockOnDistance;
                float multiplier = 1f + (config.LockOnMultiplier - 1f) * t;
                x *= multiplier;
                if (lockY) y *= multiplier;
                isLockOn = true;
            }
        }

        // 7. 最大移动限制（锁死模式跳过）
        if (config.MaxPixels > 0 && !isLockOn)
        {
            _algorithmX.MaxMovePixel(ref x, config.MaxPixels);
            if (lockY) _algorithmY.MaxMovePixel(ref y, config.MaxPixels);
        }

        // 8. 防抖
        if (config.DebounceEnabled && config.DebounceSize > 0)
        {
            bool xOk = Math.Abs(x) >= config.DebounceSize;
            bool yOk = !lockY || Math.Abs(y) >= config.DebounceSize;
            if (!xOk && !yOk) return AimResult.NoMove();
        }

        // 9. 亚像素 / 取整
        int moveX, moveY;
        if (config.SubPixelEnabled)
        {
            moveX = _algorithmX.AccumulateSubPixel(x);
            moveY = lockY ? _algorithmY.AccumulateSubPixel(y) : 0;
        }
        else
        {
            moveX = (int)Math.Round(x);
            moveY = lockY ? (int)Math.Round(y) : 0;
        }

        if (config.OneStepOnly && (moveX != 0 || moveY != 0))
        {
            moveX = Math.Sign(moveX);
            moveY = lockY ? Math.Sign(moveY) : 0;
        }

        if (moveX == 0 && moveY == 0) return AimResult.NoMove();

        return AimResult.Move(moveX, moveY);
    }

    /// <summary>重置算法状态</summary>
    public void Reset()
    {
        _algorithmX.Reset();
        _algorithmY.Reset();
        _lockedTarget = null;
        _lockedTargetDist = float.MaxValue;
        _tracker.Reset();
        _dynStableFrames = 0;
        _dynLastClassId = int.MinValue;
    }

    private void UpdateDynamicFovStable(TargetBox box)
    {
        const float eps = 3f;
        if (Math.Abs(box.X - _dynLastCx) < eps && Math.Abs(box.Y - _dynLastCy) < eps && box.ClassId == _dynLastClassId)
            _dynStableFrames++;
        else
            _dynStableFrames = 0;
        _dynLastCx = box.X;
        _dynLastCy = box.Y;
        _dynLastClassId = box.ClassId;
    }

    private TargetBox? SelectWithStickiness(
        List<TargetBox> boxes, List<int> indices,
        float cx, float cy, int stickiness)
    {
        if (indices.Count == 0) return null;

        // 找最近目标
        int nearestIdx = indices[0];
        float nearestDist = float.MaxValue;
        foreach (int idx in indices)
        {
            float dx = boxes[idx].X - cx;
            float dy = boxes[idx].Y - cy;
            float d = dx * dx + dy * dy;
            if (d < nearestDist) { nearestDist = d; nearestIdx = idx; }
        }
        nearestDist = (float)Math.Sqrt(nearestDist);

        if (_lockedTarget == null)
        {
            _lockedTarget = boxes[nearestIdx];
            _lockedTargetDist = nearestDist;
            return _lockedTarget;
        }

        // 检查锁定目标是否还在
        int lockedIdx = -1;
        float lockedDist = float.MaxValue;
        foreach (int idx in indices)
        {
            if (Math.Abs(boxes[idx].X - _lockedTarget.Value.X) < 50 &&
                Math.Abs(boxes[idx].Y - _lockedTarget.Value.Y) < 50)
            {
                float dx = boxes[idx].X - cx;
                float dy = boxes[idx].Y - cy;
                float d = (float)Math.Sqrt(dx * dx + dy * dy);
                if (d < lockedDist) { lockedDist = d; lockedIdx = idx; }
            }
        }

        if (lockedIdx >= 0)
        {
            _lockedTarget = boxes[lockedIdx];
            _lockedTargetDist = lockedDist;

            // 粘性：新目标需要比当前目标近 stickiness% 才切换
            if (stickiness > 0 && nearestIdx != lockedIdx)
            {
                float threshold = _lockedTargetDist * (1f - stickiness / 100f);
                if (nearestDist < threshold)
                {
                    _lockedTarget = boxes[nearestIdx];
                    _lockedTargetDist = nearestDist;
                }
            }
        }
        else
        {
            _lockedTarget = boxes[nearestIdx];
            _lockedTargetDist = nearestDist;
        }

        return _lockedTarget;
    }
}
