namespace AimbotLib.Models;

/// <summary>
/// 瞄准计算结果
/// </summary>
public struct AimResult
{
    /// <summary>
    /// 是否应该移动
    /// </summary>
    public bool ShouldMove { get; set; }

    /// <summary>
    /// X轴移动量
    /// </summary>
    public int MoveX { get; set; }

    /// <summary>
    /// Y轴移动量
    /// </summary>
    public int MoveY { get; set; }

    public AimResult(bool shouldMove, int moveX, int moveY)
    {
        ShouldMove = shouldMove;
        MoveX = moveX;
        MoveY = moveY;
    }

    /// <summary>
    /// 创建不移动的结果
    /// </summary>
    public static AimResult NoMove() => new(false, 0, 0);

    /// <summary>
    /// 创建移动结果
    /// </summary>
    public static AimResult Move(int x, int y) => new(true, x, y);
}
