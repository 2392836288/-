namespace VTXLib.Models;

/// <summary>
/// 瞄准计算结果
/// </summary>
public struct AimResult
{
    public bool ShouldMove { get; set; }
    public int MoveX { get; set; }
    public int MoveY { get; set; }

    /// <summary>瞄准点坐标（调试用）</summary>
    public float TargetX { get; set; }
    public float TargetY { get; set; }

    /// <summary>误差（调试用）</summary>
    public float ErrorX { get; set; }
    public float ErrorY { get; set; }

    public static AimResult Empty => new() { ShouldMove = false };
    public static AimResult NoMove() => new() { ShouldMove = false };
    public static AimResult Move(int x, int y) => new() { ShouldMove = true, MoveX = x, MoveY = y };
}
