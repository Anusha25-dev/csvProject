import time
import pandas as pd

def timed(label, fn):
    t = time.perf_counter()
    result = fn()
    print(f"{label}: {(time.perf_counter() - t) * 1000:.1f} ms")
    return result

df = timed("CSV load", lambda: pd.read_csv("data/yellow_small.csv", low_memory=False))

timed("Group by payment_type", lambda: df.groupby("payment_type")
      .agg(trips=("fare_amount", "size"), avg_fare=("fare_amount", "mean"),
           total_tips=("tip_amount", "sum")).sort_values("trips", ascending=False))

timed("Top 10 pickup zones", lambda: df.groupby("PULocationID")
      .agg(trips=("fare_amount", "size"), avg_miles=("trip_distance", "mean"))
      .nlargest(10, "trips"))

timed("Long, expensive trips", lambda: df[(df.trip_distance > 10) & (df.fare_amount > 50)]
      [["PULocationID", "DOLocationID", "trip_distance", "fare_amount", "tip_amount"]]
      .nlargest(10, "fare_amount"))