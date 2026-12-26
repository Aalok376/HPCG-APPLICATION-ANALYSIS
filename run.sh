#!/bin/bash
# Usage: ./run.sh [ranks] [grid size per rank] [seconds]
set -e
ranks=${1:-4}
grid=${2:-32}
seconds=${3:-30}
project_dir=$(cd "$(dirname "$0")" && pwd)
cd "$project_dir"

[ -d hpcg ] || git clone --depth 1 https://github.com/hpcg-benchmark/hpcg.git

if [ ! -x hpcg/build/bin/xhpcg ]; then
    mkdir -p hpcg/build
    # -rdynamic lets the profiler see function names
    (cd hpcg/build && ../configure Linux_MPI && make -j LINKFLAGS='$(CXXFLAGS) -rdynamic')
fi

mpicxx -O2 -std=c++17 -shared -fPIC mpi_profiler.cpp -o libmpiprofiler.so -ldl

rm -f profile_rank*.csv HPCG-Benchmark*.txt hpcg2*.txt
mpirun --oversubscribe -np "$ranks" -x LD_PRELOAD="$project_dir/libmpiprofiler.so" \
    hpcg/build/bin/xhpcg --nx="$grid" --ny="$grid" --nz="$grid" --rt="$seconds"

python3 report.py | tee report.txt
