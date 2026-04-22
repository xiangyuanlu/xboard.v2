# CI 片段（asserter）

本文件提供三套可直接复制的 CI 接线示例，供 GitHub Actions / GitLab CI /
本地 `make` 三种场景参考。`asserter verify` 的退出码就是 gating：0
代表通过，非 0 代表失败，`junit.xml` 可以被标准 CI 工具消费。

## 1. GitHub Actions（示例，未落地主仓库）

复制到 `.github/workflows/e2e-asserter.yml`：

```yaml
name: e2e-asserter
on:
  pull_request:
    paths:
      - 'drivers/**'
      - 'internal/**'
      - 'pkg/**'
      - 'e2e/**'
  schedule:
    - cron: '30 18 * * *'   # 02:30 CST, nightly

jobs:
  asserter:
    runs-on: ubuntu-22.04
    strategy:
      fail-fast: false
      matrix:
        mode: [ci, nightly]
        case: [modbus-basic]
    steps:
      - uses: actions/checkout@v4
      - uses: actions/setup-go@v5
        with: { go-version: '1.25.3' }
      - name: Build asserter + simctl + xboard
        run: |
          cd e2e/asserter && go build ./...
          cd ../simulators && go build ./...
          # xboard build omitted — use project's cmake step here
      - name: Run case ${{ matrix.case }} (${{ matrix.mode }})
        run: ./e2e/testcases/${{ matrix.case }}/run.sh --mode ${{ matrix.mode }}
      - name: Publish JUnit
        if: always()
        uses: mikepenz/action-junit-report@v4
        with:
          report_paths: 'e2e/testcases/${{ matrix.case }}/reports/**/junit.xml'
      - name: Upload artefacts
        if: always()
        uses: actions/upload-artifact@v4
        with:
          name: asserter-${{ matrix.case }}-${{ matrix.mode }}
          path: e2e/testcases/${{ matrix.case }}/reports/
```

关键选择：

- `ci` / `nightly` 作为 matrix 维度，两者共享代码和用例，只有 `--mode`
  和 layer 集合不同 — CI 只跑 L1/L2/L4/L5，nightly 开 L3/L6。
- `fail-fast: false` 保证 nightly job 不会因为 ci job 阻断而跳过。
- JUnit 通过 `report_paths` 通配符自动聚合到 GitHub PR 页面。

## 2. GitLab CI（示例）

```yaml
asserter:ci:
  stage: test
  image: golang:1.25.3-bookworm
  script:
    - cd e2e/asserter && go build ./... && cd -
    - ./e2e/testcases/modbus-basic/run.sh --mode ci
  artifacts:
    when: always
    reports:
      junit: e2e/testcases/modbus-basic/reports/*/junit.xml
    paths:
      - e2e/testcases/modbus-basic/reports/
```

## 3. 本地 make 片段

在 `e2e/Makefile`（或 `run.sh`）里：

```make
ASSERTER := ./e2e/asserter/cmd/asserter
CASE    ?= modbus-basic
MODE    ?= ci
LAYERS_CI      := L1,L2,L4,L5
LAYERS_NIGHTLY := L1,L2,L3,L4,L5,L6

verify:
	go run $(ASSERTER) verify \
		--case $(CASE) \
		--mode $(MODE) \
		--layers $(if $(filter nightly,$(MODE)),$(LAYERS_NIGHTLY),$(LAYERS_CI)) \
		--sim-trace   e2e/testcases/$(CASE)/sim.jsonl \
		--intent      e2e/testcases/$(CASE)/intent.jsonl \
		--xboard-trace e2e/testcases/$(CASE)/xboard.jsonl \
		--sim-doc     e2e/testcases/$(CASE)/$(CASE).sim.json \
		--reports-dir e2e/testcases/$(CASE)/reports
```

## 4. 触发策略总结

| 场景 | 模式 | 层 | 频率 | 阻塞 |
|------|------|----|------|------|
| PR 门禁 | `ci` | L1/L2/L4/L5 | 每 PR | SevError 阻塞合并 |
| 夜间长跑 | `nightly` | L1-L6 | 每天 02:30 | 仅 SevFatal 阻塞；SevError/Warn 发飞书告警 |
| 本地 smoke | `ci` | L1/L2 | 按需 | 开发者手动 |
