# scripts/to_csv.py
# Usage: python scripts/to_csv.py <output.csv> <input1.parquet> [input2.parquet ...]
import sys
import pandas as pd

out = sys.argv[1]
inputs = sys.argv[2:]

for i, f in enumerate(inputs):
    df = pd.read_parquet(f)
    df.to_csv(out, mode="w" if i == 0 else "a", header=(i == 0), index=False)
    print(f"{f}: {len(df):,} rows written")