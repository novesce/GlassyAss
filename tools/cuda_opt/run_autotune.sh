#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Host-only CUDA autotuner entrypoint. CPU-only hosts cleanly reuse generated/tuned_params.h.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ "${GLASSYASS_USE_SNAPSHOT:-0}" == "1" ]]; then
  exec python3 tools/cuda_opt/telemetry.py --snapshot-only
fi
if command -v nvidia-smi >/dev/null 2>&1 && { command -v nvcc >/dev/null 2>&1 || [[ -x /opt/cuda/bin/nvcc ]]; }; then
  exec python3 tools/cuda_opt/telemetry.py "$@"
else
  exec python3 tools/cuda_opt/telemetry.py --snapshot-only
fi
