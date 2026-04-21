using System;
using System.Collections.Generic;
using VTXLib.Models;

namespace VTXLib;

/// <summary>
/// 目标选择器：选择距离屏幕中心最近的目标
/// </summary>
public class TargetSelector
{
    /// <summary>
    /// 选择最优目标（欧氏距离最近）
    /// </summary>
    public TargetBox? SelectTarget(
        List<TargetBox> boxes,
        List<int> indices,
        float centerX, float centerY)
    {
        if (indices.Count == 0) return null;

        int minIdx = indices[0];
        float minDist = float.MaxValue;

        foreach (int idx in indices)
        {
            float dx = boxes[idx].X - centerX;
            float dy = boxes[idx].Y - centerY;
            float dist = dx * dx + dy * dy;
            if (dist < minDist)
            {
                minDist = dist;
                minIdx = idx;
            }
        }
        return boxes[minIdx];
    }

    /// <summary>
    /// 应用垂直偏移：target_y = (y + h*0.5) - (h * location)
    /// </summary>
    public static float ApplyLocationOffset(TargetBox box, float location)
    {
        return (box.Y + box.Height * 0.5f) - (box.Height * location);
    }
}
