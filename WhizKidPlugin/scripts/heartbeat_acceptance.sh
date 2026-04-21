#!/usr/bin/env bash
set -euo pipefail

# WhizKid License Heartbeat acceptance checker
# Usage:
#   bash heartbeat_acceptance.sh
#   LOG_FILE=/path/to/access.log WINDOW_LINES=4000 bash heartbeat_acceptance.sh

LOG_FILE="${LOG_FILE:-/var/log/nginx/access.log}"
WINDOW_LINES="${WINDOW_LINES:-4000}"
TARGET_PATH="${TARGET_PATH:-/license/heartbeat}"
PASS_MAX_429_RATIO="${PASS_MAX_429_RATIO:-0.20}"  # 429 <= 20%
PASS_MAX_BURST_PER_SEC="${PASS_MAX_BURST_PER_SEC:-3}" # same IP+second <= 3

if [[ ! -f "$LOG_FILE" ]]; then
  echo "[ERROR] log file not found: $LOG_FILE"
  exit 1
fi

tmp_file="$(mktemp)"
trap 'rm -f "$tmp_file"' EXIT

tail -n "$WINDOW_LINES" "$LOG_FILE" > "$tmp_file"

total_count="$(awk -v p="$TARGET_PATH" '$0 ~ p {c++} END{print c+0}' "$tmp_file")"
code_200="$(awk -v p="$TARGET_PATH" '$0 ~ p && $9=="200" {c++} END{print c+0}' "$tmp_file")"
code_429="$(awk -v p="$TARGET_PATH" '$0 ~ p && $9=="429" {c++} END{print c+0}' "$tmp_file")"

if [[ "$total_count" -eq 0 ]]; then
  echo "[WARN] no $TARGET_PATH traffic in last $WINDOW_LINES log lines"
  exit 2
fi

ratio_429="$(awk -v n429="$code_429" -v t="$total_count" 'BEGIN { if (t==0) print 0; else printf "%.4f", (n429/t) }')"
ratio_200="$(awk -v n200="$code_200" -v t="$total_count" 'BEGIN { if (t==0) print 0; else printf "%.4f", (n200/t) }')"

max_burst="$(awk -v p="$TARGET_PATH" '
  $0 ~ p {
    gsub(/\[/, "", $4);
    split($4, t, ":");
    sec = t[1] ":" t[2] ":" t[3] ":" t[4];
    k = $1 "|" sec;
    cnt[k]++;
  }
  END{
    m=0;
    for (k in cnt) if (cnt[k] > m) m=cnt[k];
    print m+0;
  }' "$tmp_file")"

echo "=== WhizKid Heartbeat Acceptance ==="
echo "log_file: $LOG_FILE"
echo "window_lines: $WINDOW_LINES"
echo "path: $TARGET_PATH"
echo "total: $total_count"
echo "code_200: $code_200 (ratio=$ratio_200)"
echo "code_429: $code_429 (ratio=$ratio_429)"
echo "max_same_ip_per_second: $max_burst"
echo

echo "--- top 10 status codes ---"
awk -v p="$TARGET_PATH" '$0 ~ p {print $9}' "$tmp_file" | sort | uniq -c | sort -nr | head -n 10 || true
echo

echo "--- top 10 burst ip@sec ---"
awk -v p="$TARGET_PATH" '
  $0 ~ p {
    gsub(/\[/, "", $4);
    split($4, t, ":");
    sec = t[1] ":" t[2] ":" t[3] ":" t[4];
    print $1, sec;
  }' "$tmp_file" | sort | uniq -c | sort -nr | head -n 10 || true
echo

pass_ratio="$(awk -v r="$ratio_429" -v limit="$PASS_MAX_429_RATIO" 'BEGIN{print (r<=limit)?1:0}')"
pass_burst=0
if [[ "$max_burst" -le "$PASS_MAX_BURST_PER_SEC" ]]; then
  pass_burst=1
fi

if [[ "$pass_ratio" -eq 1 && "$pass_burst" -eq 1 ]]; then
  echo "[PASS] 429 ratio and burst are within thresholds."
  exit 0
fi

echo "[FAIL] thresholds exceeded:"
echo "  - max allowed 429 ratio: $PASS_MAX_429_RATIO"
echo "  - max allowed same-ip-per-second burst: $PASS_MAX_BURST_PER_SEC"
exit 3
