import csv
import glob
from collections import defaultdict

profile_files = sorted(glob.glob("profile_rank*.csv"))
if not profile_files:
    raise SystemExit("No profile_rank*.csv files here. Run run.sh first.")

by_type = defaultdict(lambda: [0, 0, 0.0])
by_location = defaultdict(lambda: [0, 0, 0.0])

print("Rank   Total(s)   MPI(s)   Compute(s)   MPI %")
for path in profile_files:
    rank = path.removeprefix("profile_rank").removesuffix(".csv")
    total_seconds, mpi_seconds = 0.0, 0.0
    for row in csv.DictReader(open(path)):
        seconds = float(row["seconds"])
        if row["mpi_call"] == "TOTAL_RUN":
            total_seconds = seconds
            continue
        mpi_seconds += seconds
        location = (row["mpi_call"], row["function"], row["caller"])
        for table, key in ((by_type, row["mpi_call"]), (by_location, location)):
            table[key][0] += int(row["calls"])
            table[key][1] += int(row["bytes"])
            table[key][2] += seconds
    print(f"{rank:>4} {total_seconds:10.2f} {mpi_seconds:8.2f} {total_seconds - mpi_seconds:12.2f} "
          f"{100 * mpi_seconds / total_seconds:7.1f}")

def print_table(title, table):
    print(f"\n{title} (summed over all ranks)")
    print(f"{'calls':>10} {'MB':>10} {'seconds':>9}  name")
    for key, (calls, size, seconds) in sorted(table.items(), key=lambda item: -item[1][2]):
        name = key if isinstance(key, str) else f"{key[0]} in {key[1]} <- {key[2]}"
        print(f"{calls:>10} {size / 1e6:10.2f} {seconds:9.3f}  {name}")

print_table("By MPI call", by_type)
print_table("By location", by_location)
