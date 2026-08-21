# Verification

The automated test creates four files, including one exact duplicate pair and one same-size file with different bytes. DupScout must return only the exact pair.

The first-user run scans `examples/demo-files` and writes `duplicates.json`. It finds one group with three identical report files and shows 110 reclaimable bytes.

Verified output:

```text
DupScout scanned 4 files (223 B)
Exact duplicate groups: 1
Potential space to reclaim: 110 B
```
