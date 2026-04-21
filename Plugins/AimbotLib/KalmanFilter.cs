using System;

namespace AimbotLib;

/// <summary>
/// 卡尔曼滤波器，用于预测目标位置
/// 完全按照原始C++逻辑实现
/// 4状态: x, y, dx, dy
/// 2测量: x, y
/// </summary>
public class KalmanFilter
{
    private const int StateNum = 4;   // 状态值4×1矩阵(x,y,δx,δy)
    private const int MeasureNum = 2; // 测量值2×1矩阵(x,y)

    // 转移矩阵A (4x4)
    private readonly float[,] _transitionMatrix;
    // 测量矩阵H (2x4)
    private readonly float[,] _measurementMatrix;
    // 过程噪声协方差Q (4x4)
    private readonly float[,] _processNoiseCov;
    // 测量噪声协方差R (2x2)
    private readonly float[,] _measurementNoiseCov;
    // 后验误差协方差P (4x4)
    private float[,] _errorCovPost;
    // 后验状态估计 (4x1)
    private float[] _statePost;
    // 测量值 (2x1)
    private readonly float[] _measurement;

    public KalmanFilter()
    {
        // 转移矩阵A: [[1,0,1,0],[0,1,0,1],[0,0,1,0],[0,0,0,1]]
        _transitionMatrix = new float[,]
        {
            { 1, 0, 1, 0 },
            { 0, 1, 0, 1 },
            { 0, 0, 1, 0 },
            { 0, 0, 0, 1 }
        };

        // 测量矩阵H: 单位矩阵 (2x4)
        _measurementMatrix = new float[,]
        {
            { 1, 0, 0, 0 },
            { 0, 1, 0, 0 }
        };

        // 过程噪声协方差Q: 1e-2 × 单位矩阵 (4x4)
        _processNoiseCov = new float[,]
        {
            { 1e-2f, 0, 0, 0 },
            { 0, 1e-2f, 0, 0 },
            { 0, 0, 1e-2f, 0 },
            { 0, 0, 0, 1e-2f }
        };

        // 测量噪声协方差R: 1e-1 × 单位矩阵 (2x2)
        _measurementNoiseCov = new float[,]
        {
            { 1e-1f, 0 },
            { 0, 1e-1f }
        };

        // 后验误差协方差P: 1 × 单位矩阵 (4x4)
        _errorCovPost = new float[,]
        {
            { 1, 0, 0, 0 },
            { 0, 1, 0, 0 },
            { 0, 0, 1, 0 },
            { 0, 0, 0, 1 }
        };

        // 后验状态估计初始化为0
        _statePost = new float[StateNum];
        _measurement = new float[MeasureNum];
    }

    /// <summary>
    /// 预测并更新
    /// </summary>
    /// <param name="x">X坐标（引用传递，会被修改为预测值）</param>
    /// <param name="y">Y坐标（引用传递，会被修改为预测值）</param>
    public void Predict(ref float x, ref float y)
    {
        float tempX = x;
        float tempY = y;

        // 预测: x' = A * x
        float[] statePre = MatrixVectorMultiply(_transitionMatrix, _statePost);

        // 返回预测值
        x = statePre[0];
        y = statePre[1];

        // 更新测量值
        _measurement[0] = tempX;
        _measurement[1] = tempY;

        // 预测误差协方差: P' = A * P * A^T + Q
        float[,] errorCovPre = MatrixAdd(
            MatrixMultiply(MatrixMultiply(_transitionMatrix, _errorCovPost), Transpose(_transitionMatrix)),
            _processNoiseCov);

        // 卡尔曼增益: K = P' * H^T * (H * P' * H^T + R)^-1
        float[,] hpt = MatrixMultiply(errorCovPre, Transpose(_measurementMatrix));
        float[,] s = MatrixAdd(MatrixMultiply(_measurementMatrix, hpt), _measurementNoiseCov);
        float[,] sInv = Inverse2x2(s);
        float[,] gain = MatrixMultiply(hpt, sInv);

        // 更新状态: x = x' + K * (z - H * x')
        float[] hx = MatrixVectorMultiply(_measurementMatrix, statePre);
        float[] innovation = new float[] { _measurement[0] - hx[0], _measurement[1] - hx[1] };
        float[] correction = MatrixVectorMultiply(gain, innovation);
        for (int i = 0; i < StateNum; i++)
            _statePost[i] = statePre[i] + correction[i];

        // 更新误差协方差: P = (I - K * H) * P'
        float[,] kh = MatrixMultiply(gain, _measurementMatrix);
        float[,] iMinusKh = MatrixSubtract(Identity(StateNum), kh);
        _errorCovPost = MatrixMultiply(iMinusKh, errorCovPre);
    }

    #region 矩阵运算辅助方法
    private static float[,] Identity(int n)
    {
        float[,] result = new float[n, n];
        for (int i = 0; i < n; i++) result[i, i] = 1;
        return result;
    }

    private static float[,] Transpose(float[,] m)
    {
        int rows = m.GetLength(0), cols = m.GetLength(1);
        float[,] result = new float[cols, rows];
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < cols; j++)
                result[j, i] = m[i, j];
        return result;
    }

    private static float[,] MatrixMultiply(float[,] a, float[,] b)
    {
        int aRows = a.GetLength(0), aCols = a.GetLength(1);
        int bCols = b.GetLength(1);
        float[,] result = new float[aRows, bCols];
        for (int i = 0; i < aRows; i++)
            for (int j = 0; j < bCols; j++)
                for (int k = 0; k < aCols; k++)
                    result[i, j] += a[i, k] * b[k, j];
        return result;
    }

    private static float[] MatrixVectorMultiply(float[,] m, float[] v)
    {
        int rows = m.GetLength(0), cols = m.GetLength(1);
        float[] result = new float[rows];
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < cols; j++)
                result[i] += m[i, j] * v[j];
        return result;
    }

    private static float[,] MatrixAdd(float[,] a, float[,] b)
    {
        int rows = a.GetLength(0), cols = a.GetLength(1);
        float[,] result = new float[rows, cols];
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < cols; j++)
                result[i, j] = a[i, j] + b[i, j];
        return result;
    }

    private static float[,] MatrixSubtract(float[,] a, float[,] b)
    {
        int rows = a.GetLength(0), cols = a.GetLength(1);
        float[,] result = new float[rows, cols];
        for (int i = 0; i < rows; i++)
            for (int j = 0; j < cols; j++)
                result[i, j] = a[i, j] - b[i, j];
        return result;
    }

    private static float[,] Inverse2x2(float[,] m)
    {
        float det = m[0, 0] * m[1, 1] - m[0, 1] * m[1, 0];
        if (Math.Abs(det) < 1e-10f) det = 1e-10f; // 防止除零
        return new float[,]
        {
            { m[1, 1] / det, -m[0, 1] / det },
            { -m[1, 0] / det, m[0, 0] / det }
        };
    }
    #endregion
}
