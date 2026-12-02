#!/usr/bin/env bash
# PROBE, removed before merge: MPICH, laid out as the MPI port's build
# script reads an installation (include/mpi.h, the shared lib/libmpi).
set -euxo pipefail
sudo apt-get update
sudo apt-get install --yes --no-install-recommends mpich libmpich-dev
mpiexec --version
ls -l /usr/lib/x86_64-linux-gnu/mpich /usr/lib/x86_64-linux-gnu/mpich/lib || true
prefix=/usr/lib/x86_64-linux-gnu/mpich
if [[ ! -e $prefix/include/mpi.h || ! -e $prefix/lib/libmpi.so ]]; then
  header="$(dpkg -L libmpich-dev | grep -m 1 -E '/mpi\.h$')"
  prefix=$RUNNER_TEMP/mpich
  mkdir -p "$prefix/lib"
  ln -s "$(dirname "$header")" "$prefix/include"
  ln -s /usr/lib/x86_64-linux-gnu/libmpich.so "$prefix/lib/libmpi.so"
fi
ls -lL "$prefix/include/mpi.h" "$prefix/lib/libmpi.so"
echo "CABIN_SDK_MPI_DIR=$prefix" >>"$GITHUB_ENV"
