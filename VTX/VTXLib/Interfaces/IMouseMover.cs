namespace VTXLib.Interfaces;

/// <summary>
/// 鼠标移动接口，由调用方实现具体的硬件移动逻辑
/// </summary>
public interface IMouseMover
{
    void Move(int x, int y);
}
