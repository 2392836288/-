namespace VTXLib.Models;

/// <summary>
/// 目标边界框（中心坐标格式）
/// </summary>
public struct TargetBox
{
    public float X { get; set; }
    public float Y { get; set; }
    public float Width { get; set; }
    public float Height { get; set; }
    public int ClassId { get; set; }

    public TargetBox(float x, float y, float width, float height, int classId = 0)
    {
        X = x;
        Y = y;
        Width = width;
        Height = height;
        ClassId = classId;
    }
}
