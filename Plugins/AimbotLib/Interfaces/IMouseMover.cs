namespace AimbotLib.Interfaces;

/// <summary>
/// 鼠标移动接口，由调用方实现具体的硬件移动逻辑
/// </summary>
public interface IMouseMover
{
    /// <summary>
    /// 移动鼠标
    /// </summary>
    /// <param name="x">X轴移动量</param>
    /// <param name="y">Y轴移动量</param>
    void Move(int x, int y);
}
