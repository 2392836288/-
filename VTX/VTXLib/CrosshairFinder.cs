using VTXLib.Models;

namespace VTXLib;

/// <summary>
/// CrosshairFinder: 直接在推理帧 BGRA 数据中扫描 HSV 色段，定位准星质心。
/// 不依赖任何 WinAPI / BitBlt，线程安全（调用方保证帧数据有效期内不释放）。
/// </summary>
public class CrosshairFinder
{
    /// <summary>
    /// 在帧数据中扫描准星颜色，返回质心坐标。
    /// </summary>
    public (float x, float y)? Find(CrosshairFinderConfig cfg,
                                     byte[] bgraData, int frameWidth, int frameHeight, int stride)
    {
        if (!cfg.Enabled || cfg.Segments.Count == 0) return null;
        if (bgraData == null || bgraData.Length == 0) return null;

        int r   = cfg.ScanRadius;
        int cx0 = frameWidth  / 2;
        int cy0 = frameHeight / 2;

        int xMin = Math.Max(0, cx0 - r);
        int xMax = Math.Min(frameWidth  - 1, cx0 + r);
        int yMin = Math.Max(0, cy0 - r);
        int yMax = Math.Min(frameHeight - 1, cy0 + r);

        int r2 = r * r;

        double sumX = 0, sumY = 0;
        int count = 0;

        for (int py = yMin; py <= yMax; py++)
        {
            int dy = py - cy0;
            for (int px = xMin; px <= xMax; px++)
            {
                int dx = px - cx0;
                if (dx * dx + dy * dy > r2) continue;

                int off = py * stride + px * 4;
                if (off + 2 >= bgraData.Length) continue;

                byte b = bgraData[off];
                byte g = bgraData[off + 1];
                byte rv = bgraData[off + 2];

                foreach (var seg in cfg.Segments)
                {
                    if (!seg.Enabled) continue;
                    if (seg.Match(rv, g, b))
                    {
                        sumX += px;
                        sumY += py;
                        count++;
                        break;
                    }
                }
            }
        }

        if (count < cfg.MinMatchPixels) return null;

        return ((float)(sumX / count), (float)(sumY / count));
    }

    /// <summary>重置状态</summary>
    public void Reset() { }
}
