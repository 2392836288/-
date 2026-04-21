using System;

namespace VTXLib.Algorithm;

/// <summary>
/// 零GC卡尔曼滤波器（4状态: x,y,vx,vy；2测量: x,y）
/// 所有矩阵运算展开为标量，无堆分配
/// </summary>
public class KalmanFilter
{
    // 状态
    public float X;
    public float Y;
    public float Vx;
    public float Vy;

    // 误差协方差矩阵 P (4x4对称，10个独立元素)
    private float p00, p01, p02, p03;
    private float       p11, p12, p13;
    private float             p22, p23;
    private float                   p33;

    // 噪声参数（可调）
    public float Q = 0.01f;   // 过程噪声（越大越相信运动模型）
    public float R = 0.1f;    // 测量噪声（越大越平滑但滞后）

    private bool _initialized;

    public KalmanFilter()
    {
        Reset();
    }

    /// <summary>用第一帧测量值初始化</summary>
    public void Init(float x, float y)
    {
        X = x; Y = y; Vx = 0; Vy = 0;
        // P = I * 10（初始不确定性大）
        p00 = 10; p01 = 0; p02 = 0; p03 = 0;
                  p11 = 10; p12 = 0; p13 = 0;
                            p22 = 10; p23 = 0;
                                      p33 = 10;
        _initialized = true;
    }

    /// <summary>预测步骤（状态转移 x = F*x，P = F*P*F' + Q*I）</summary>
    public void Predict()
    {
        if (!_initialized) return;

        // 状态转移：x += vx, y += vy
        X += Vx;
        Y += Vy;
        // Vx, Vy 不变

        // P = F*P*F' + Q*I，F = [[1,0,1,0],[0,1,0,1],[0,0,1,0],[0,0,0,1]]
        // 展开后（利用对称性）：
        float q = Q;
        float np00 = p00 + p02 + p20() + p22 + q;
        float np01 = p01 + p03 + p21() + p23;
        float np02 = p02 + p22;
        float np03 = p03 + p23;
        float np11 = p11 + p13 + p31() + p33 + q;
        float np12 = p12 + p32();
        float np13 = p13 + p33;
        float np22 = p22 + q;
        float np23 = p23;
        float np33 = p33 + q;

        p00 = np00; p01 = np01; p02 = np02; p03 = np03;
        p11 = np11; p12 = np12; p13 = np13;
        p22 = np22; p23 = np23;
        p33 = np33;
    }

    /// <summary>更新步骤（融合测量值）</summary>
    public void Update(float measX, float measY)
    {
        if (!_initialized) { Init(measX, measY); return; }

        // S = H*P*H' + R*I，H = [[1,0,0,0],[0,1,0,0]]
        // H*P*H' = [[p00, p01],[p01, p11]]
        float s00 = p00 + R;
        float s01 = p01;
        float s11 = p11 + R;

        // S 逆（2x2）
        float det = s00 * s11 - s01 * s01;
        if (MathF.Abs(det) < 1e-10f) det = 1e-10f;
        float inv00 =  s11 / det;
        float inv01 = -s01 / det;
        float inv11 =  s00 / det;

        // K = P*H'*S^-1，P*H' = [[p00,p01],[p01,p11],[p02,p12],[p03,p13]]
        float ph00 = p00; float ph01 = p01;
        float ph10 = p01; float ph11 = p11;
        float ph20 = p02; float ph21 = p12;
        float ph30 = p03; float ph31 = p13;

        // K = PH * Sinv (4x2 * 2x2 = 4x2)
        float k00 = ph00 * inv00 + ph01 * inv01;
        float k01 = ph00 * inv01 + ph01 * inv11;
        float k10 = ph10 * inv00 + ph11 * inv01;
        float k11 = ph10 * inv01 + ph11 * inv11;
        float k20 = ph20 * inv00 + ph21 * inv01;
        float k21 = ph20 * inv01 + ph21 * inv11;
        float k30 = ph30 * inv00 + ph31 * inv01;
        float k31 = ph30 * inv01 + ph31 * inv11;

        // 新息
        float innov0 = measX - X;
        float innov1 = measY - Y;

        // 状态更新
        X  += k00 * innov0 + k01 * innov1;
        Y  += k10 * innov0 + k11 * innov1;
        Vx += k20 * innov0 + k21 * innov1;
        Vy += k30 * innov0 + k31 * innov1;

        // P = (I - K*H) * P，展开
        float np00 = p00 - k00 * p00 - k01 * p01;
        float np01 = p01 - k00 * p01 - k01 * p11;
        float np02 = p02 - k00 * p02 - k01 * p12;
        float np03 = p03 - k00 * p03 - k01 * p13;
        float np11 = p11 - k10 * p01 - k11 * p11;
        float np12 = p12 - k10 * p02 - k11 * p12;
        float np13 = p13 - k10 * p03 - k11 * p13;
        float np22 = p22 - k20 * p02 - k21 * p12;
        float np23 = p23 - k20 * p03 - k21 * p13;
        float np33 = p33 - k30 * p03 - k31 * p13;

        p00 = np00; p01 = np01; p02 = np02; p03 = np03;
        p11 = np11; p12 = np12; p13 = np13;
        p22 = np22; p23 = np23;
        p33 = np33;
    }

    public void Reset()
    {
        X = Y = Vx = Vy = 0;
        p00 = p11 = p22 = p33 = 10;
        p01 = p02 = p03 = p12 = p13 = p23 = 0;
        _initialized = false;
    }

    // 对称元素访问
    private float p20() => p02;
    private float p21() => p12;
    private float p31() => p13;
    private float p32() => p23;
}
