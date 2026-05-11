#!/usr/bin/env bash
set -u
FILE="/tmp/e2e-xlsx-probe/xtemplate.v2/import/2_5_14_1_1_1_2.xlsx"
which python3
python3 -c "import openpyxl; print(openpyxl.__version__)" 2>&1
if [ $? -ne 0 ]; then
  echo "installing openpyxl..."
  pip3 install --quiet openpyxl 2>&1 | tail -3
fi
python3 - <<'PY'
import openpyxl, sys, json
wb = openpyxl.load_workbook("/tmp/e2e-xlsx-probe/xtemplate.v2/import/2_5_14_1_1_1_2.xlsx", data_only=True)
print("sheets:", wb.sheetnames)
for s in wb.sheetnames:
    ws = wb[s]
    print(f"\n=== {s} ({ws.max_row}r x {ws.max_column}c) ===")
    for i, row in enumerate(ws.iter_rows(values_only=True), 1):
        print(i, list(row))
        if i >= 20:
            print("  ...")
            break
PY
