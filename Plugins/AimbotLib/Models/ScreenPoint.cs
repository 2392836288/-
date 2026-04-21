namespace AimbotLib.Models;

/// <summary>
/// 屏幕坐标点信息
/// </summary>
public struct ScreenPoint
{
    /// <summary>
    /// 捕获区域原点X
    /// </summary>
    public float OriginX { get; set; }

    /// <summary>
    /// 捕获区域原点Y
    /// </summary>
    public float OriginY { get; set; }

    /// <summary>
    /// 屏幕中心X
    /// </summary>
    public float CenterX { get; set; }

    /// <summary>
    /// 屏幕中心Y
    /// </summary>
    public float CenterY { get; set; }

    /// <summary>
    /// 捕获宽度
    /// </summary>
    public int CapWidth { get; set; }

    /// <summary>
    /// 捕获高度
    /// </summary>
    public int CapHeight { get; set; }

    public ScreenPoint(float originX, float originY, float centerX, float centerY, int capWidth, int capHeight)
    {
        OriginX = originX;
        OriginY = originY;
        CenterX = centerX;
        CenterY = centerY;
        CapWidth = capWidth;
        CapHeight = capHeight;
    }
}
