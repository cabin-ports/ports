#!/usr/bin/env bash
# PROBE, removed before merge.  The claim under test: started by its own
# mpiexec, each process of the distribution's MPICH is alone in its
# world.  The script fails if the two processes share one.
set -euxo pipefail
sudo apt-get update
sudo apt-get install --yes --no-install-recommends mpich libmpich-dev
mpicc -o "$RUNNER_TEMP/hello" .github/probe/hello.c
mpiexec -n 2 "$RUNNER_TEMP/hello" | tee "$RUNNER_TEMP/hello.out"
[[ $(grep -c '^world size 1$' "$RUNNER_TEMP/hello.out") == 2 ]]
