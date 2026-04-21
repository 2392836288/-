namespace VTXLib.Models;

/// <summary>
/// 屏幕坐标点信息
/// </summary>
public struct ScreenPoint
{
    public float OriginX { get; set; }
    public float OriginY { get; set; }
    public float CenterX { get; set; }
    public float CenterY { get; set; }
    public int CapWidth { get; set; }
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
