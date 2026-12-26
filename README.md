# Communication vs compute profiling of HPCG with OpenMPI and PMPI

## Setup (Windows 11: use WSL2 Ubuntu; run `wsl --install` in PowerShell first)
    sudo apt update && sudo apt install -y build-essential git python3 openmpi-bin libopenmpi-dev
    bash run.sh 4 32 30      # ranks, grid size per rank, seconds

Keep the folder inside the Linux home directory (~), not /mnt/c.

## How it works
PMPI gives every MPI function a second name, PMPI_X. The profiler defines MPI_X,
starts a timer, calls PMPI_X and records time, bytes and the calling function.
LD_PRELOAD loads it into HPCG, so HPCG's source is not changed.
Compute time = run time (MPI_Init to MPI_Finalize) - time inside MPI.

## Communication in HPCG
| Type | MPI calls | Where | Why |
|---|---|---|---|
| Point-to-point, neighbours | MPI_Irecv, MPI_Send, MPI_Wait | ExchangeHalo, used by SYMGS and SpMV | swap boundary values |
| Collective, global | MPI_Allreduce | dot products in CG | one global sum |
| Collective, setup/reporting | MPI_Allreduce, MPI_Bcast, MPI_Barrier | setup, checks, report | not the main solver |

## Where compute goes
See "Benchmark Time Summary" in HPCG-Benchmark*.txt (MG, SpMV, DDOT, WAXPBY).
These cover the timed solver phase only and include any communication inside each kernel.
MG contains the SYMGS smoother.

## Limits
- Time in MPI includes waiting for other ranks, not only data transfer.
- The profiler covers the whole run, including setup and reference runs.
- Irecv and Send both list bytes, so do not add them (same data, both ends).

## Experiments for the report (run on your machine, save report.txt each time)
1. Ranks 1, 2, 4 with grid 32: how does MPI % change?
2. Ranks 4 with grid 16, 32, 64: a bigger grid should lower MPI % (less surface per volume).

## Results (4 processes, WSL on one laptop)
| Grid per process | MPI share |
|---|---|
| 16^3 | 30.8% |
| 32^3 | 17.9% |
| 64^3 | 9.6% |

Full details are in report.pdf. Raw outputs are in results/.
