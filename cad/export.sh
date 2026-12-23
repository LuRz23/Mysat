#!/usr/bin/env bash
# Exporte chaque pièce en STL + 3MF dans cad/out/ (orientation d'impression incluse).
# Usage : ./export.sh [pièce ...]      Options OpenSCAD en plus : SCAD_ARGS='-D tilt=20' ./export.sh
set -euo pipefail
cd "$(dirname "$0")"
parts=("$@"); [ ${#parts[@]} -eq 0 ] && parts=(body cradle ring_holder rear_cap fork_right fork_left base turret base_plate base_plate_c1 base_plate_c2 wing wing_c1 wing_c2 test_fit tpu_kit)
mkdir -p out
for p in "${parts[@]}"; do
  ( for ext in stl 3mf; do
      openscad -q -o "out/mtg_i2_${p}.${ext}" -D "part=\"${p}\"" ${SCAD_ARGS:-} mtg_i2.scad
    done; echo "ok  ${p}" ) &
  while [ "$(jobs -r | wc -l)" -ge 4 ]; do sleep 0.2; done
done
wait
