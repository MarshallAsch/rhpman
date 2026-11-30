#!/usr/bin/env bash
# Generate human-mobility traces for rhpman-example --mobilityModel=trace with
# BonnMotion (https://sys.cs.uos.de/bonnmotion/). BonnMotion is not installed
# by this script; its `bm` launcher (and Java) must already be on PATH.
#
# Usage: scripts/gen-bonnmotion-trace.sh [output-dir] [seed]
#
# Writes <output-dir>/slaw-160.ns_movements and <output-dir>/smooth-160.ns_movements
# (160 nodes, 1000 x 1000 m, 2400 s), then run e.g.
#   ./ns3 run 'rhpman-example --mobilityModel=trace --mobilityTrace=/abs/path/slaw-160.ns_movements'
set -euo pipefail

out="${1:-.}"
seed="${2:-7}"

if ! command -v bm >/dev/null 2>&1; then
  echo "error: BonnMotion 'bm' not found on PATH (needs Java); install it from https://sys.cs.uos.de/bonnmotion/" >&2
  exit 1
fi

mkdir -p "$out"
cd "$out"

nodes=160
width=1000
length=1000
duration=2400

# SLAW (Lee et al. 2009): self-similar waypoints, Levy walk flights at 1 m/s,
# truncated power-law pauses. Values are BonnMotion's defaults, spelled out.
bm -f slaw-160 SLAW -n "$nodes" -x "$width" -y "$length" -d "$duration" -R "$seed" \
  -w 1000 -p 10 -P 50 -b 1 -h 0.75 -l 3 -r 50 -Q 5 -W 5

# SMOOTH (Munjal et al. 2011): clustered locations, power-law flights and pauses.
#   -g range (m, = wifiRadius), -h clusters, -k flight exponent alpha,
#   -l/-m min/max flight (m), -o pause exponent beta, -p/-q min/max pause (s)
bm -f smooth-160 SMOOTH -n "$nodes" -x "$width" -y "$length" -d "$duration" -R "$seed" \
  -g 100 -h 30 -k 1.45 -l 1 -m 1000 -o 1.5 -p 10 -q 600

# Export to ns-2 format. -b disables NSFile's default 10 m border so the
# coordinates stay inside the 1000 x 1000 m simulation area.
bm NSFile -f slaw-160 -b
bm NSFile -f smooth-160 -b

echo "wrote $(pwd)/slaw-160.ns_movements and $(pwd)/smooth-160.ns_movements"
