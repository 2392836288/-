# VTX 开发任务日志

---

## 任务目标
基于原始版本（79e8630）持续迭代 VTXPlugin，保持代码干净可编译。

---

## 当前状态
- 已完成：
  - 还原到原始版本（79e8630），编译通过
  - 输出目录整理为 `VTXPlugin/bin/Release/VTXPlugin/`，只含 4 个 dll，无 pdb/deps/runtimes
  - 删除找色 EMA 平滑功能（`EmaAlpha`）
  - cb.py 编译后自动删除 `net9.0-windows` 原始输出目录，Release 下只剩 `VTXPlugin/`
- 进行中：无
- 待开始：无

---

## 已做决策

| 决策 | 理由 | 排除的方案及原因 |
|---|---|---|
| 回溯到 79e8630 原始版本 | 三槽位等中间版本改动混乱，原始版本最干净 | 保留 186c3c8（task8简化版）：逻辑已偏离原始设计 |
| 输出只保留 4 个 dll | 插件加载只需要这几个，其余文件是噪音 | 保留 pdb/deps：调试用不到，用户不需要 |
| 编译后删除 net9.0-windows 目录 | Release 下只留干净的 VTXPlugin 文件夹，避免混淆 | 保留原始目录：多余噪音 |
| 删除找色 EMA 平滑 | 质心直接输出已够用，EMA 增加延迟无实际收益 | 保留 EMA：响应变慢，参数难调 |
| 目标选择用 ClassConfig + Priority + Location | 原始设计，head/body 各有优先级和 Y 偏移 | 三槽位：过度设计，已废弃；MinConfidence 简化版：丢失了 Location 功能 |

---

## 待解决问题
- [x] 删除找色 EMA 平滑功能（`EmaAlpha`、`_emaX/Y`、`_emaInit`）——已完成，编译通过

---

## 关键约束
- 编译必须用 `python cb.py`，失败会自动 git reset --hard 回溯
- DLL 输出路径：`VTXPlugin/bin/Release/VTXPlugin/VTXPlugin.dll`
- 改动前需告知用户确认

---

## 参考资料
- 原始版本 commit：`79e8630`（init: 初始提交，2026-03-22）
- 当前 HEAD：`79e8630`
- doap 源码全套：`d:\AI\kiro项目\doap源码全套开源`
  - 优先级选目标：`core.py` → `select_target_by_priority()`
  - 目标筛选/评分：`core.py` → `aim_bot_func()`
  - PID 控制：`pid.py`
  - 找色逻辑：无（doap 不用找色）
- dopasense 2.2.7：`d:\AI\kiro项目\dopasense_2.2.7`（无源码，仅 exe+配置）
  - 找色参考（`language.json`）：
    - 矩形检测区域（宽/高可分别设置，比圆形更灵活）
    - 脱靶检测（`miss_threshold`，准星偏离超阈值判定脱靶）
    - 时间滤波窗口（比 EMA 更灵活的平滑方式）
    - 最小面积过滤（过滤小噪点像素块）
    - 颜色用 HEX + 容差（比 HSV 范围段更直观）
  - 目标选择参考：
    - 双瞄准部位（`aim_position` + `aim_position_2`，靠近哪个瞄哪个）
    - 三权重评分（距离权重 + 中心权重 + 大小权重）
    - 动态范围（收缩时长 + 恢复时长）
    - 持续瞄准模式（切换开关，不用一直按键）
