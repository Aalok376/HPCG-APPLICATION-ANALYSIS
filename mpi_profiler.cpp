// PMPI profiler: we define MPI_X, time it, then call the real PMPI_X.
#include <mpi.h>
#include <execinfo.h>
#include <dlfcn.h>
#include <cxxabi.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>

struct CallStats { long calls = 0; long long bytes = 0; double seconds = 0; };
static std::map<std::string, CallStats> statsByCallSite;   // key: "MPI_X,function,caller"
static double programStartTime = 0;

static std::string functionName(void* address) {
    Dl_info info;
    if (!dladdr(address, &info) || !info.dli_sname) return "unknown";
    char* readable = abi::__cxa_demangle(info.dli_sname, nullptr, nullptr, nullptr);
    std::string name = readable ? readable : info.dli_sname;
    free(readable);
    return name.substr(0, name.find('('));
}

static void record(const char* mpiName, double seconds, long long bytes) {
    void* stack[4];
    int depth = backtrace(stack, 4);   // record, MPI_X, function, caller
    std::string key = std::string(mpiName) + "," +
        (depth > 2 ? functionName(stack[2]) : "unknown") + "," +
        (depth > 3 ? functionName(stack[3]) : "unknown");
    CallStats& stats = statsByCallSite[key];
    stats.calls++;
    stats.bytes += bytes;
    stats.seconds += seconds;
}

static long long messageBytes(int count, MPI_Datatype type) {
    int typeSize;
    PMPI_Type_size(type, &typeSize);
    return (long long)count * typeSize;
}

#define TIMED(name, bytes, realCall)               \
    double start = PMPI_Wtime();                   \
    int result = realCall;                         \
    record(name, PMPI_Wtime() - start, bytes);     \
    return result;

int MPI_Init(int* argc, char*** argv) {
    int result = PMPI_Init(argc, argv);
    programStartTime = PMPI_Wtime();
    return result;
}

int MPI_Send(const void* buffer, int count, MPI_Datatype type, int dest, int tag, MPI_Comm comm) {
    TIMED("MPI_Send", messageBytes(count, type), PMPI_Send(buffer, count, type, dest, tag, comm))
}

int MPI_Irecv(void* buffer, int count, MPI_Datatype type, int source, int tag, MPI_Comm comm, MPI_Request* request) {
    TIMED("MPI_Irecv", messageBytes(count, type), PMPI_Irecv(buffer, count, type, source, tag, comm, request))
}

int MPI_Wait(MPI_Request* request, MPI_Status* status) {
    TIMED("MPI_Wait", 0, PMPI_Wait(request, status))
}

int MPI_Allreduce(const void* input, void* output, int count, MPI_Datatype type, MPI_Op op, MPI_Comm comm) {
    TIMED("MPI_Allreduce", messageBytes(count, type), PMPI_Allreduce(input, output, count, type, op, comm))
}

int MPI_Bcast(void* buffer, int count, MPI_Datatype type, int root, MPI_Comm comm) {
    TIMED("MPI_Bcast", messageBytes(count, type), PMPI_Bcast(buffer, count, type, root, comm))
}

int MPI_Barrier(MPI_Comm comm) {
    TIMED("MPI_Barrier", 0, PMPI_Barrier(comm))
}

int MPI_Finalize() {
    double totalSeconds = PMPI_Wtime() - programStartTime;
    int rank;
    PMPI_Comm_rank(MPI_COMM_WORLD, &rank);

    std::string fileName = "profile_rank" + std::to_string(rank) + ".csv";
    FILE* file = fopen(fileName.c_str(), "w");
    if (file) {
        fprintf(file, "mpi_call,function,caller,calls,bytes,seconds\n");
        fprintf(file, "TOTAL_RUN,-,-,1,0,%f\n", totalSeconds);
        for (auto& [callSite, stats] : statsByCallSite)
            fprintf(file, "%s,%ld,%lld,%f\n", callSite.c_str(), stats.calls, stats.bytes, stats.seconds);
        fclose(file);
    }
    return PMPI_Finalize();
}
