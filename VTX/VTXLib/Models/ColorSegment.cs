namespace VTXLib.Models;

/// <summary>
/// 单个 HSV 色段配置
/// </summary>
public class ColorSegment
{
    public string Name { get; set; } = "色段";
    public bool Enabled { get; set; } = true;

    // HSV 范围（H: 0~360, S: 0~255, V: 0~255）
    public float HMin { get; set; } = 0f;
    public float HMax { get; set; } = 360f;
    public float SMin { get; set; } = 0f;
    public float SMax { get; set; } = 255f;
    public float VMin { get; set; } = 0f;
    public float VMax { get; set; } = 255f;

    /// <summary>
    /// 判断 RGB 像素是否匹配本色段
    /// </summary>
    public bool Match(byte r, byte g, byte b)
    {
        RgbToHsv(r, g, b, out float h, out float s, out float v);
        return h >= HMin && h <= HMax
            && s >= SMin && s <= SMax
            && v >= VMin && v <= VMax;
    }

    public static void RgbToHsv(byte r, byte g, byte b, out float h, out float s, out float v)
    {
        float rf = r / 255f, gf = g / 255f, bf = b / 255f;
        float max = MathF.Max(rf, MathF.Max(gf, bf));
        float min = MathF.Min(rf, MathF.Min(gf, bf));
        float delta = max - min;

        v = max * 255f;
        s = max < 1e-6f ? 0f : (delta / max) * 255f;

        if (delta < 1e-6f) { h = 0f; return; }
        if (max == rf)      h = 60f * (((gf - bf) / delta) % 6f);
        else if (max == gf) h = 60f * (((bf - rf) / delta) + 2f);
        else                h = 60f * (((rf - gf) / delta) + 4f);
        if (h < 0f) h += 360f;
    }
}
