#!/usr/bin/env bash
# PROBE, removed before merge: MPICH, laid out as the MPI port's build
# script reads an installation (include/mpi.h, the shared lib/libmpi).
# The distribution's own directory will not do: its `include` is a link
# that leads out of it, and its library is named libmpich.
set -euxo pipefail
sudo apt-get update
sudo apt-get install --yes --no-install-recommends mpich libmpich-dev
mpiexec --version
prefix=$RUNNER_TEMP/mpich
mkdir -p "$prefix/lib"
cp -rL /usr/include/x86_64-linux-gnu/mpich "$prefix/include"
cp -L /usr/lib/x86_64-linux-gnu/libmpich.so "$prefix/lib/libmpi.so"
ls -l "$prefix/include/mpi.h" "$prefix/lib/libmpi.so"
echo "CABIN_SDK_MPI_DIR=$prefix" >>"$GITHUB_ENV"
