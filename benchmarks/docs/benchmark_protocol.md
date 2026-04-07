# MAPF 批量对比实验协议（CBS / PIBT / LaCAM）

本文档与 `benchmarks/instances/` 中归档的实例共同构成 **ground truth**；复现实验时应使用相同版本脚本与相同实例文件。

## 地图（相对 `benchmarks/` 根目录）

| 类型   | 相对路径 |
|--------|-----------|
| empty  | `maps/empty-32-32.map` |
| random | `maps/random-32-32-20.map` |
| room   | `maps/room-32-32-8.map` |
| maze   | `maps/maze-32-32-2.map` |

## 智能体数量 N（每图 10 档，步长 5）

- **empty**：40, 45, …, 85  
- **random**：25, 30, …, 70  
- **room**：20, 25, …, 65  
- **maze**：15, 20, …, 60  

## 实例数量

对每个 **(地图, N)** 生成 **100** 个 instance：`instance_id = 0 … 99`。

## 可走格与障碍

- 解析 MovingAI **octile** `.map`：在 `map` 节之后按行读取。  
- 字符 `@`、`T` 为障碍；其余为可走。  
- **可走格排序**（用于确定性）：按 **行优先** `(row, col)`，即先 `y` 升序，再 `x` 升序（与地图文件从上到下、每行从左到右一致）。内部存储为 `(x, y)` 与 MovingAI scen 一致（`x`=列，`y`=行）。

## PRNG 与种子

- 语言：**Python 3**，模块 `random`，类 **`random.Random`**（不用全局 `random.seed` 以外的副作用）。  
- **BASE_SEED**（整数）：默认 **`20260403`**（可在生成脚本参数 `--base-seed` 覆盖）。  
- 每个实例的 RNG 种子为 64 位确定性混合（跨平台一致）：

```text
seed_64 = SHA256( UTF-8("MAPF_BENCH_v1" | BASE_SEED | map_stem | N | instance_id ) ) 的前 8 字节，按 little-endian 解释为无符号整数
```

其中 `map_stem` 为目录名，如 `empty-32-32`、`random-32-32-20`。

- 对每个实例：`rng = Random()`，再 `rng.seed(seed_64)`（Python 3.2+ 接受任意大整数）。

## 抽样规则

1. 设 `F` 为排序后的可走格列表（长度 `|F|`）。若 `|F| < 2N`，该 `(地图, N)` 无法生成，脚本应报错退出。  
2. 使用上述 `rng` 对 **`F` 的索引列表** `0..|F|-1` 做一次 **Fisher–Yates 洗牌**。  
3. 取洗牌后前 **`2N`** 个格，依次为 `p[0]…p[2N-1]`。  
4. 第 `i` 个 agent（`i = 0…N-1`）：`start = p[2i]`，`goal = p[2i+1]`。  
5. 若存在 `start == goal`（同一格），丢弃并重试该 instance 的生成，**最多 1000 次**；仍失败则报错（理论上极低概率）。  

由此保证：所有起点/终点均在可走格上，且 **`2N` 个位置两两不同**（无多 agent 同占一格）。

## 实例文件格式

- 每个 instance 一个 **MovingAI `version 1` `.scen`** 文件（UTF-8，LF），共 `N` 个 agent 行（无表头以外的额外 agent）。  
- 每行制表符分隔，字段与标准一致：  
  `bucket\tmap_filename\twidth\theight\tsx\tsy\tgx\tgy\toptimal_length`  
  - `map_filename` 仅为地图**文件名**（如 `empty-32-32.map`），便于阅读；运行求解器时地图路径由调用方传入。  
  - `optimal_length` 对生成实例记为 **`0.0`**（占位）。

## 清单

生成完成后写入 `instances/manifest.json`（相对 `benchmarks/`），包含 `base_seed`、地图列表、每个 instance 的 `scen` 相对路径及 `N`、`instance_id`。

## 成功判据（求解阶段）

- **成功**：无顶点/边冲突，且每个 agent 到达各自 goal。  
- **失败**：仍输出各算法定义的 **best-effort** 解（见各仓库说明）；统计时 `success=false`。

## 时间限制（目标）

- **搜索阶段 1 秒**：应在各求解器 **内部** 计时；当前仓库若尚未接入，批量脚本可用进程级超时作为过渡，以协议为准逐步对齐。
