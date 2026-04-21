using System;
using System.Collections.Generic;
using AimbotLib.Models;

namespace AimbotLib;

/// <summary>
/// 目标选择器，从多个目标中选择最优目标
/// 基于欧几里得距离选择最近目标
/// </summary>
public class TargetSelector
{
    /// <summary>
    /// 选择最优目标（距离屏幕中心最近的目标）
    /// </summary>
    /// <param name="boxes">所有目标边界框</param>
    /// <param name="indices">有效目标索引列表</param>
    /// <param name="point">屏幕坐标信息</param>
    /// <returns>选中的目标，如果没有有效目标则返回null</returns>
    public TargetBox? SelectTarget(
        List<TargetBox> boxes,
        List<int> indices,
        ScreenPoint point)
    {
        if (indices.Count == 0) return null;

        int minIdx = 0;
        float minDist = float.MaxValue;

        for (int i = 0; i < indices.Count; i++)
        {
            int idx = indices[i];
            float distance = CalculateEuclideanDistance(boxes[idx], point);
            if (distance < minDist)
            {
                minDist = distance;
                minIdx = idx;
            }
        }

        return boxes[minIdx];
    }

    /// <summary>
    /// 计算欧几里得距离（平方）
    /// </summary>
    private static float CalculateEuclideanDistance(TargetBox box, ScreenPoint point)
    {
        float dx = (point.OriginX + box.X) - point.CenterX;
        float dy = (point.OriginY + box.Y) - point.CenterY;
        return dx * dx + dy * dy;
    }

    /// <summary>
    /// 应用垂直偏移计算
    /// 公式: target_y = (target_y + height × 0.5) - (height × location)
    /// </summary>
    public static float ApplyLocationOffset(TargetBox box, float location)
    {
        return (box.Y + box.Height * 0.5f) - (box.Height * location);
    }
}
