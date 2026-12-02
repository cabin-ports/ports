/* PROBE, removed before merge. */
#include <mpi.h>
#include <stdio.h>

int main(int argc, char **argv) {
    int size = 0;
    MPI_Init(&argc, &argv);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    printf("world size %d\n", size);
    MPI_Finalize();
    return 0;
}
