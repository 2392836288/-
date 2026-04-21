using VortexVisual.Models;
using VTXLib.Models;

namespace VTXPlugin;

/// <summary>
/// SDK Detection → TargetBox
/// </summary>
public static class DetectionConverter
{
    /// <summary>
    /// 批量转换检测结果
    /// </summary>
    public static List<TargetBox> Convert(IReadOnlyList<Detection> detections)
    {
        var result = new List<TargetBox>(detections.Count);
        foreach (var d in detections)
            result.Add(new TargetBox(d.X, d.Y, d.Width, d.Height, d.ClassId));
        return result;
    }

    /// <summary>
    /// 单个转换
    /// </summary>
    public static TargetBox Convert(Detection d)
        => new TargetBox(d.X, d.Y, d.Width, d.Height, d.ClassId);
}
