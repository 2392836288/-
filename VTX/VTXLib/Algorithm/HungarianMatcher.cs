using System;
using System.Collections.Generic;

namespace VTXLib.Algorithm;

/// <summary>
/// 匈牙利算法（Kuhn-Munkres），O(n³)，零GC（复用内部数组）
/// 求代价矩阵的最小权完美匹配
/// </summary>
public class HungarianMatcher
{
    private const int MaxN = 32;

    private readonly float[] _u = new float[MaxN + 1];
    private readonly float[] _v = new float[MaxN + 1];
    private readonly int[]   _p = new int[MaxN + 1];
    private readonly int[]   _way = new int[MaxN + 1];

    /// <summary>
    /// 求最优匹配
    /// </summary>
    /// <param name="cost">代价矩阵 cost[i,j]，行=追踪目标，列=检测框</param>
    /// <param name="rows">行数（追踪目标数）</param>
    /// <param name="cols">列数（检测框数）</param>
    /// <param name="assignment">输出：assignment[i] = j 表示第i行匹配第j列，-1=未匹配</param>
    /// <param name="threshold">代价超过此值视为无效匹配</param>
    public void Solve(float[,] cost, int rows, int cols, int[] assignment, float threshold = float.MaxValue)
    {
        int n = Math.Max(rows, cols);
        if (n == 0 || n > MaxN) { for (int i = 0; i < rows; i++) assignment[i] = -1; return; }

        // 初始化
        for (int i = 0; i <= n; i++) { _u[i] = 0; _v[i] = 0; _p[i] = 0; _way[i] = 0; }

        // 扩展代价矩阵（补0到方阵）
        Span<float> minVal = stackalloc float[MaxN + 1];
        Span<bool>  used   = stackalloc bool[MaxN + 1];
        for (int i = 1; i <= n; i++)
        {
            _p[0] = i;
            int j0 = 0;
            for (int j = 0; j <= n; j++) { minVal[j] = float.MaxValue; used[j] = false; }

            do
            {
                used[j0] = true;
                int i0 = _p[j0], j1 = -1;
                float delta = float.MaxValue;

                for (int j = 1; j <= n; j++)
                {
                    if (used[j]) continue;
                    int ri = i0 - 1, ci = j - 1;
                    float c = (ri < rows && ci < cols) ? cost[ri, ci] : 0f;
                    float val = c - _u[i0] - _v[j];
                    if (val < minVal[j]) { minVal[j] = val; _way[j] = j0; }
                    if (minVal[j] < delta) { delta = minVal[j]; j1 = j; }
                }

                for (int j = 0; j <= n; j++)
                {
                    if (used[j]) { _u[_p[j]] += delta; _v[j] -= delta; }
                    else minVal[j] -= delta;
                }
                j0 = j1;
            } while (_p[j0] != 0);

            do { int j1 = _way[j0]; _p[j0] = _p[j1]; j0 = j1; } while (j0 != 0);
        }

        // 提取结果
        for (int i = 0; i < rows; i++) assignment[i] = -1;
        for (int j = 1; j <= n; j++)
        {
            int row = _p[j] - 1;
            int col = j - 1;
            if (row >= 0 && row < rows && col < cols)
            {
                float c = cost[row, col];
                assignment[row] = c <= threshold ? col : -1;
            }
        }
    }
}
