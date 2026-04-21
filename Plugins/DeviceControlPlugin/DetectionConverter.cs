using AimbotLib.Models;
using VortexVisual.Models;

namespace DeviceControlPlugin;

/// <summary>
/// Detection 到 AimbotLib 数据格式的转换器
/// </summary>
public static class DetectionConverter
{
    /// <summary>
    /// 将 Detection 列表转换为 AimbotLib 所需的数据格式
    /// </summary>
    /// <param name="detections">检测结果列表</param>
    /// <returns>TargetBox 列表、索引列表、类别列表</returns>
    public static (List<TargetBox> boxes, List<int> indices, List<int> classes) 
        Convert(IReadOnlyList<Detection> detections)
    {
        var boxes = new List<TargetBox>(detections.Count);
        var indices = new List<int>(detections.Count);
        var classes = new List<int>(detections.Count);
        
        for (int i = 0; i < detections.Count; i++)
        {
            var det = detections[i];
            // Detection 的 X, Y 是中心坐标，与 TargetBox 一致
            boxes.Add(new TargetBox(det.X, det.Y, det.Width, det.Height));
            indices.Add(i);
            classes.Add(det.ClassId);
        }
        
        return (boxes, indices, classes);
    }
    
    /// <summary>
    /// 根据帧尺寸构建 ScreenPoint
    /// </summary>
    /// <param name="frameWidth">帧宽度</param>
    /// <param name="frameHeight">帧高度</param>
    /// <returns>ScreenPoint 结构</returns>
    public static ScreenPoint BuildScreenPoint(int frameWidth, int frameHeight)
    {
        return new ScreenPoint(
            originX: 0,
            originY: 0,
            centerX: frameWidth / 2f,
            centerY: frameHeight / 2f,
            capWidth: frameWidth,
            capHeight: frameHeight
        );
    }
}
