#!/bin/bash
# usage: play.sh STEPS        plays the steps in a file in the emulator, without sound
# NETHER_HARNESS is the folder of pinesy-harness, NETHER_IMAGES a folder for SD card
# images. NETHER_BUILD is debug (the default) or release. The run is in build/runs/.
set -e
: "${NETHER_HARNESS:?is not set: the folder of pinesy-harness}"
: "${NETHER_IMAGES:?is not set: a folder for SD card images}"
export NETHER_GAME=$(cd "$(dirname "$0")/../.." && pwd)
export NETHER_BUILD=${NETHER_BUILD:-debug}
export NETHER_MAP=$NETHER_GAME/build/$NETHER_BUILD/tmp/NetherEarth.map
export NETHER_STEPS=$(cd "$(dirname "$1")" && pwd)/$(basename "$1")
name=$(basename "$1" .txt)
export PINESY_HARNESS_PROBE=$NETHER_GAME/test/next/drive.lua
export PINESY_HARNESS_RUNS=$NETHER_GAME/build/runs/$name
export PINESY_HARNESS_IMAGES=$NETHER_IMAGES/$name
mkdir -p "$PINESY_HARNESS_RUNS" "$PINESY_HARNESS_IMAGES"
cd "$NETHER_HARNESS"
exec ./run.py "$NETHER_GAME/test/next/play.scn"
