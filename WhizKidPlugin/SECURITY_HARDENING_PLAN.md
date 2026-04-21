# WhizKidPlugin 加固改动清单（vcxproj 对应）

> 目标：**不改业务逻辑**前提下，提高 DLL 逆向成本与篡改成本。  
> 范围：`WhizKidPlugin.vcxproj`、发布流程、源码混淆优先级。

---

## 0) 当前状态快照（基于现有项目）

`Release|x64` 已具备：
- `Optimization=MaxSpeed`
- `WholeProgramOptimization=true`
- `FunctionLevelLinking=true`
- `IntrinsicFunctions=true`
- Link: `OptimizeReferences=true` + `EnableCOMDATFolding=true`

这些是好的，建议保留。

---

## 1) vcxproj 级别加固（按优先级）

## P0（优先立刻做）

### 1.1 收紧导出符号（最重要）
- 目标：只暴露插件必要导出函数（如 `VortexCreatePlugin`、`VortexDestroyPlugin`、`VortexSetImGuiContext`）。
- 做法：
  1. 增加 `.def` 文件（例如 `WhizKidPlugin.exports.def`）。
  2. 在 `Link` 中增加 `ModuleDefinitionFile` 指向该 `.def`。
- 影响：不改逻辑，只改变导出面，降低逆向入口可见性。

### 1.2 禁止对外分发 PDB
- 目标：避免外部直接拿到符号/函数信息。
- 做法：
  - 保持 `GenerateDebugInformation=true` 仅用于内部排查；发布包移除 `.pdb`。
  - 若支持 CI，做“构建产物分离”：内部工件含 PDB，外发包不含。

### 1.3 统一开启安全编译选项（Release）
在 `Release|x64` 的 `ClCompile` 中确认/新增：
- `BufferSecurityCheck=true`（`/GS`）
- `ControlFlowGuard=Guard`（`/guard:cf`）

在 `Release|x64` 的 `Link` 中确认/新增：
- `RandomizedBaseAddress=true`（ASLR）
- `DataExecutionPrevention=true`（DEP/NX）
- `ControlFlowGuard=Guard`（`/guard:cf`）

> 注：你当前已有 `DYNAMICBASE/NXCOMPAT`，CFG 建议补齐并做兼容测试。

### 1.4 关闭不必要 RTTI（可选）
- 目标：减少类型信息暴露。
- 做法：`RuntimeTypeInfo=false`（`/GR-`）
- 前提：确认代码未依赖 `dynamic_cast/typeid`。

---

## P1（第二阶段）

### 1.5 字符串最小暴露（不改逻辑）
- 目标：避免二进制中明文出现关键关键词（接口路径、策略词、特征字符串）。
- 做法：
  - 对高敏字符串做运行时拼接/轻度编码。
  - 日志文案和内部调试字符串分离：Release 下尽量不包含敏感语义。

### 1.6 启用最小化日志策略
- 目标：降低逆向者通过日志路径定位流程。
- 做法：
  - Release 默认关闭详细日志。
  - 保留必要错误码，不输出算法关键状态细节。

### 1.7 完整性校验（轻量）
- 目标：检测 DLL 被 patch。
- 做法：
  - 启动时对关键函数段做哈希校验（仅告警/降级，不崩溃）。

---

## P2（后续增强）

### 1.8 商业混淆/虚拟化（仅关键函数）
- 对授权判断、关键 PID 控制流程做有限保护，不建议全量。

### 1.9 反调试（轻量）
- 常见调试器探测 + 频率限制，避免误杀正常用户。

---

## 2) 可直接改的 vcxproj 配置项（建议值）

> 以下是“建议目标值”，请先在 `Release|x64` 应用，再验证兼容性。

- `ClCompile`
  - `BufferSecurityCheck` = `true`
  - `ControlFlowGuard` = `Guard`
  - `RuntimeTypeInfo` = `false`（若可行）

- `Link`
  - `ControlFlowGuard` = `Guard`
  - `GenerateDebugInformation` = `true`（内部保留）
  - 发布流程中移除 `.pdb`
  - `ModuleDefinitionFile` = `WhizKidPlugin.exports.def`

---

## 3) 源码文件混淆优先级名单（建议）

## 优先级 A（必须优先）
1. `WhizKidPlugin.cpp`
   - 授权相关：`activate/validate/heartbeat`、签名逻辑、设备ID逻辑。
2. `WhizKid.Pipeline.cpp`
   - 核心控制算法（动态阈值 / 微分预测 / 复杂模式切换）。
3. `WhizKid.DynamicThresholdPID.cpp`
   - 动态阈值 PID 核心实现（你新增的关键资产）。

## 优先级 B（第二批）
4. `WhizKid.Aim.cpp`
   - 类别筛选、锁定范围、冻结、跟踪接入主逻辑。
5. `WhizKid.Config.cpp`
   - 参数落盘结构、兼容字段映射、关键默认值。

## 优先级 C（按需）
6. `WhizKid.Threads.cpp`
7. `WhizKid.Plankton.cpp`
8. `WhizKid.UI.cpp`（通常不建议重混淆，容易影响调试）

---

## 4) 发布流程建议（不改代码逻辑）

1. CI 生成两类产物：
   - 内部包：`dll + pdb`
   - 外发包：`dll`（不含 `pdb/lib/exp`）
2. 外发前执行：
   - 签名（如有证书）
   - 哈希记录（用于完整性追踪）
3. 建立版本映射表：
   - 版本号 -> git commit -> 内部PDB归档位置

---

## 5) 本文档后续操作建议

你后续每次加固后，按下面方式更新本文档：
- 在“0) 当前状态快照”追加日期与改动
- 在每条条目前打勾：`[ ]` -> `[x]`
- 在末尾追加“回滚方案”

---

## 6) 备注

- 本清单聚焦“提高逆向成本”，不是绝对防护。
- 不改变业务逻辑前提下，优先做“导出面收紧 + PDB分离 + CFG + 字符串收敛”。
