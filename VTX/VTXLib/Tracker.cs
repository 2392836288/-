using System;
using System.Collections.Generic;
using VTXLib.Algorithm;
using VTXLib.Models;

namespace VTXLib;

/// <summary>
/// 卡尔曼滤波 + 匈牙利匹配的多目标轨迹关联
/// </summary>
public class Tracker
{
    private const int MaxTargets = 32;

    private readonly KalmanFilter[] _filters = new KalmanFilter[MaxTargets];
    private readonly int[]   _age     = new int[MaxTargets];   // 存活帧数
    private readonly int[]   _missed  = new int[MaxTargets];   // 连续未匹配帧数
    private readonly int[]   _hits    = new int[MaxTargets];   // 连续匹配帧数
    private readonly bool[]  _active  = new bool[MaxTargets];
    private int _count;

    // 匈牙利求解器（复用，零GC）
    private readonly HungarianMatcher _matcher = new();
    private readonly float[,] _costMatrix = new float[MaxTargets, MaxTargets];
    private readonly int[]    _assignment  = new int[MaxTargets];

    // 追踪结果缓存
    private readonly List<TrackedTarget> _results = new(MaxTargets);

    /// <summary>最大连续丢失帧数（超过则删除轨迹）</summary>
    public int MaxAge { get; set; } = 3;

    /// <summary>最少连续命中帧数（达到后才输出，防止误检）</summary>
    public int MinHits { get; set; } = 1;

    /// <summary>匹配距离阈值（像素）</summary>
    public float MatchThreshold { get; set; } = 80f;

    public Tracker()
    {
        for (int i = 0; i < MaxTargets; i++)
            _filters[i] = new KalmanFilter();
    }

    /// <summary>
    /// 每帧更新，返回稳定的追踪目标列表
    /// </summary>
    public List<TrackedTarget> Update(List<TargetBox> detections)
    {
        _results.Clear();
        int detCount = Math.Min(detections.Count, MaxTargets);

        // 1. 预测所有活跃轨迹
        for (int i = 0; i < _count; i++)
        {
            if (_active[i]) _filters[i].Predict();
        }

        // 2. 构建代价矩阵（欧氏距离）
        int activeCount = 0;
        Span<int> activeIdx = stackalloc int[MaxTargets];
        for (int i = 0; i < _count; i++)
            if (_active[i]) activeIdx[activeCount++] = i;

        for (int ai = 0; ai < activeCount; ai++)
        {
            int i = activeIdx[ai];
            for (int j = 0; j < detCount; j++)
            {
                float dx = _filters[i].X - detections[j].X;
                float dy = _filters[i].Y - detections[j].Y;
                _costMatrix[ai, j] = MathF.Sqrt(dx * dx + dy * dy);
            }
        }

        // 3. 匈牙利匹配
        _matcher.Solve(_costMatrix, activeCount, detCount, _assignment, MatchThreshold);

        // 4. 更新匹配到的轨迹
        Span<bool> detMatched = stackalloc bool[MaxTargets];
        for (int ai = 0; ai < activeCount; ai++)
        {
            int i = activeIdx[ai];
            int j = _assignment[ai];
            if (j >= 0)
            {
                _filters[i].Update(detections[j].X, detections[j].Y);
                _missed[i] = 0;
                _hits[i]++;
                _age[i]++;
                detMatched[j] = true;
            }
            else
            {
                _missed[i]++;
                _hits[i] = 0;
                if (_missed[i] > MaxAge)
                    _active[i] = false;
            }
        }

        // 5. 为未匹配的检测框创建新轨迹
        for (int j = 0; j < detCount; j++)
        {
            if (detMatched[j]) continue;
            int slot = FindFreeSlot();
            if (slot < 0) continue;
            _filters[slot].Init(detections[j].X, detections[j].Y);
            _age[slot] = 1;
            _missed[slot] = 0;
            _hits[slot] = 1;
            _active[slot] = true;
            if (slot >= _count) _count = slot + 1;
        }

        // 6. 收集输出（命中次数达标的轨迹）
        for (int i = 0; i < _count; i++)
        {
            if (!_active[i]) continue;
            if (_hits[i] < MinHits) continue;
            _results.Add(new TrackedTarget(
                id: i,
                x: _filters[i].X,
                y: _filters[i].Y,
                vx: _filters[i].Vx,
                vy: _filters[i].Vy
            ));
        }

        return _results;
    }

    public void Reset()
    {
        for (int i = 0; i < _count; i++)
        {
            _active[i] = false;
            _filters[i].Reset();
        }
        _count = 0;
        _results.Clear();
    }

    /// <summary>同步卡尔曼噪声参数到所有活跃轨迹</summary>
    public void SetKalmanNoise(float q, float r)
    {
        for (int i = 0; i < _count; i++)
        {
            if (!_active[i]) continue;
            _filters[i].Q = q;
            _filters[i].R = r;
        }
    }

    private int FindFreeSlot()
    {
        for (int i = 0; i < MaxTargets; i++)
            if (!_active[i]) return i;
        return -1;
    }
}

/// <summary>追踪目标（卡尔曼输出）</summary>
public readonly struct TrackedTarget
{
    public readonly int   Id;
    public readonly float X;
    public readonly float Y;
    public readonly float Vx;
    public readonly float Vy;

    public TrackedTarget(int id, float x, float y, float vx, float vy)
    {
        Id = id; X = x; Y = y; Vx = vx; Vy = vy;
    }
}
