#!/usr/bin/env bash
# Stops the corpus if MemAvailable drops below 4 GB (Legion froze on 2026-12-11 under combined load).
while pgrep -f "bash diag/corpus_pos.sh" >/dev/null; do
  avail=$(awk "/MemAvailable/ {print int(\$2/1024)}" /proc/meminfo)
  if [ "$avail" -lt 4096 ]; then
    echo "$(date +%T) MemAvailable=${avail}MB < 4096 — stopping corpus" >> diag/corpus.log
    pkill -f "bash diag/corpus_pos.sh"; pkill -f crossband_bench
    exit 1
  fi
  sleep 5
done
