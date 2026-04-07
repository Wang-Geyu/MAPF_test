# MAPF 批量基准

本目录只保留这套三算法对比实验真正需要的内容：

- 固定地图
- 固定生成协议
- 固定 instance 集
- 批量运行脚本
- 运行输出目录

更完整的整体说明见仓库根目录 `README.md`。

## 目录说明

| 路径 | 说明 |
|------|------|
| `docs/benchmark_protocol.md` | 实例生成与评测协议 |
| `maps/*.map` | 4 张固定 MovingAI 地图 |
| `instances/<map-stem>/Nxxx/inst_yyy.scen` | 预生成的 4000 个 instance |
| `instances/manifest.json` | 全部 instance 清单 |
| `scripts/generate_instances.py` | 实例生成脚本 |
| `scripts/run_batch.py` | 三算法批量运行脚本 |
| `runs/` | 运行输出目录，默认可安全清空 |

## 快速使用

### 生成实例

```powershell
python "benchmarks/scripts/generate_instances.py" --root "benchmarks"
```

### 小规模试跑

```powershell
python "benchmarks/scripts/run_batch.py" --root "benchmarks" --max-jobs 10
```

### 全量运行

```powershell
python "benchmarks/scripts/run_batch.py" --root "benchmarks"
```

## 关键参数

- `--cbs-time-ms`
  - CBS 内部搜索预算，默认 `1000ms`
- `--pibt-time-ms`
  - PIBT 内部搜索预算，默认 `1000ms`
- `--lacam-time-sec`
  - LaCAM 内部搜索预算，默认 `1s`
- `--timeout-sec`
  - 外部兜底超时
- `--max-jobs`
  - 仅运行前 N 个 job
- `--dry-run`
  - 只打印命令，不实际运行

## 输出语义

- `CBS`
  - 成功时输出 `exact`
  - 超时/失败时尽量输出 `joint_goal_candidate`
- `PIBT`
  - 成功时输出 `exact`
  - 失败时尽量输出 `prefix`
- `LaCAM`
  - 成功时输出 `exact`
  - 失败时尽量输出 `prefix`

## 说明

- 每张地图有 10 档 `N`
- 每个 `(map, N)` 有 100 个 instance
- 三个算法使用完全相同的 `map + scen`
- 全量实验总调用数为 `12000`
