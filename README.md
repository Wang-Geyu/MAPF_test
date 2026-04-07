# MAPF Benchmark Suite

本仓库整理了一套用于比较 `CBS`、`PIBT`、`LaCAM` 三种 MAPF 算法的统一实验环境，目标是让三个算法在**相同地图、相同 agent 数量、相同 instance** 上运行，并输出统一格式的结果文件，便于横向比较。

## 功能概览

- 统一使用 `MovingAI .map + .scen` 作为输入。
- 为 4 张地图、每图 10 档 `N`、每个 `(map, N)` 生成 100 个固定 instance。
- 用同一批 instance 依次调用 `CBS`、`PIBT`、`LaCAM`。
- 输出统一的 `summary.csv` 和逐实例结果文件。
- 当算法未在预算内得到 exact 解时，尽量保留当前 best-effort 路径。

## 三个算法的失败输出语义

- `CBS`：输出 `joint_goal_candidate`
  - 是当前搜索中选出的 best-effort 联合路径。
  - 所有 agent 都有从 start 到 goal 的路径，但**可能仍有冲突**。
- `PIBT`：输出 `prefix`
  - 是从起点出发的合法前缀。
  - 表示算法在当前预算内推进到的位置。
- `LaCAM`：输出 `prefix`
  - 含义与 `PIBT` 类似，也是合法前缀。

## 目录结构

- `benchmarks/`
  - `maps/`：4 张固定地图
  - `instances/`：预生成的 4000 个 instance
  - `docs/benchmark_protocol.md`：实例生成与评测协议
  - `scripts/generate_instances.py`：实例生成脚本
  - `scripts/run_batch.py`：批量对比脚本
  - `runs/`：运行结果输出目录
- `ConflictBasedSearch-master/ConflictBasedSearch/`：CBS
- `pibt2/`：PIBT
- `lacam/`：LaCAM

## 构建方法

以下示例基于 Windows + CMake + Visual Studio 2022。

### CBS

```powershell
cmake -S "ConflictBasedSearch-master/ConflictBasedSearch" -B "ConflictBasedSearch-master/ConflictBasedSearch/build" -G "Visual Studio 17 2022"
cmake --build "ConflictBasedSearch-master/ConflictBasedSearch/build" --config Release --target cbs
```

生成：

- `ConflictBasedSearch-master/ConflictBasedSearch/build/Release/cbs.exe`

### PIBT

```powershell
cmake -S "pibt2" -B "pibt2/build" -G "Visual Studio 17 2022"
cmake --build "pibt2/build" --config Release --target mapf
```

生成：

- `pibt2/build/Release/mapf.exe`

### LaCAM

```powershell
cmake -S "lacam" -B "lacam/build" -G "Visual Studio 17 2022"
cmake --build "lacam/build" --config Release --target main
```

生成：

- `lacam/build/Release/main.exe`

## 使用方法

### 1. 重新生成 instance

```powershell
python "benchmarks/scripts/generate_instances.py" --root "benchmarks"
```

### 2. 试运行前 10 个 instance

```powershell
python "benchmarks/scripts/run_batch.py" --root "benchmarks" --max-jobs 10
```

### 3. 跑完整实验

```powershell
python "benchmarks/scripts/run_batch.py" --root "benchmarks"
```

完整实验规模为：

- 4 张地图
- 每张图 10 档 agent 数量
- 每个 `(map, N)` 100 个 instance
- 3 个算法

合计 `3 * 4 * 10 * 100 = 12000` 次调用。

## 关键参数

- `--cbs-time-ms`
  - CBS 内部搜索预算，默认 `1000`
- `--pibt-time-ms`
  - PIBT 内部预算，单位毫秒，默认 `1000`
- `--lacam-time-sec`
  - LaCAM 内部预算，单位秒，默认 `1`
- `--timeout-sec`
  - 外部进程兜底超时，不是主要评测预算
- `--max-jobs`
  - 只运行前 N 个 job，适合烟雾测试
- `--algorithms`
  - 指定要跑的算法子集，如 `cbs,pibt,lacam`

## 输出内容

每次批量运行会在 `benchmarks/runs/<timestamp>/` 下生成：

- `summary.csv`
  - 每行对应一次 `(instance, algorithm)` 调用
- `results/<algo>/...`
  - 标准化结果文件
- `stdout/<algo>/...`
  - 求解器标准输出
- `stderr/<algo>/...`
  - 求解器标准错误

## 结果字段说明

- `status`
  - `success` / `partial` / `fail` / `error` / `timeout`
- `plan_type`
  - `exact` / `prefix` / `joint_goal_candidate` / `none`
- `agents_at_goal`
  - 最后一步到达目标点的 agent 数
- `remaining_sum_dist`
  - 最后一步到各自目标的剩余距离和
- `soc`
  - sum of costs
- `makespan`
  - 最大路径长度

## 建议使用方式

- 日常调试：`--max-jobs 1` 或 `--max-jobs 10`
- 正式比较：保持三个算法内部预算一致，再跑全量 12000 次
- 分析失败样例时，优先看：
  - `summary.csv`
  - 对应 `results/.../*.txt`
  - 对应 `stdout/` 与 `stderr/`
