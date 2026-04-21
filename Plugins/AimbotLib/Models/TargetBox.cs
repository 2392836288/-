namespace AimbotLib.Models;

/// <summary>
/// 目标边界框
/// </summary>
public struct TargetBox
{
    /// <summary>
    /// 边界框中心X坐标
    /// </summary>
    public float X { get; set; }

    /// <summary>
    /// 边界框中心Y坐标
    /// </summary>
    public float Y { get; set; }

    /// <summary>
    /// 边界框宽度
    /// </summary>
    public float Width { get; set; }

    /// <summary>
    /// 边界框高度
    /// </summary>
    public float Height { get; set; }

    public TargetBox(float x, float y, float width, float height)
    {
        X = x;
        Y = y;
        Width = width;
        Height = height;
    }
}
