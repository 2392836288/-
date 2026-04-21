namespace DeviceControlPlugin;

public class LurkerDevice
{
    private readonly SerialCom _serial = new();

    public bool Init(int com) => _serial.Open(com, 57600);

    public void Move(int x, int y)
    {
        x = Math.Clamp(x, -127, 127);
        y = Math.Clamp(y, -127, 127);
        string hexCommand = string.Format("57AB0200{0:X2}{1:X2}00",
            x >= 0 ? x : 256 + x,
            y >= 0 ? y : 256 + y);
        _serial.WriteHex(hexCommand);
    }

    public void LClick() => _serial.WriteHex("57AB0201000000");
    public void LClickUp() => _serial.WriteHex("57AB0200000000");
    public void Close() => _serial.Close();
}
