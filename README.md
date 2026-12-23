# Sensor Stream Lab

Assistant-authored C++17 portfolio demonstration. The fixtures simulate
temperature and airborne-particle readings. No sensor, firmware, network,
hardware validation, personal data, or performance benchmark is involved.

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic main.cpp -o /tmp/sensor-stream
/tmp/sensor-stream --demo
printf '0,18000,4\n1,19000,5\n' | /tmp/sensor-stream 1 2
sh test.sh
```

Input is one headerless `seq,temp_millic,pm25_ug_m3` record per line, with
decimal integers, no spaces or quotes, and at most 64 bytes before the
newline (including an optional CR). The reader discards oversized records
without buffering the discarded bytes. Sequence is uint32, temperature is
−50,000 to 100,000 millicelsius, and PM2.5 is 0–2,000 µg/m³. The first valid
sequence establishes a baseline. Forward modular distances 1 through
2³¹−1 are accepted; duplicates, backward sequence numbers and the ambiguous
half-range distance are stale. This assumes no forward jump of 2³¹ or more.

Capacity and batch are 1–4,096. A single-threaded producer supplies one
physical record per step; the logger drains its FIFO every batch and at EOF.
An overloaded producer is never blocked: the bounded ring drops the newest
record, preserving queued order. This is a deterministic overflow simulation,
not a threaded or real-time implementation.

| Counter | Meaning |
| --- | --- |
| records | Physical input lines inspected, including rejects. |
| malformed | Invalid schema, ranges, or record length. |
| stale | Well-formed but duplicate, backward or ambiguous sequence. |
| missing | Gaps between observed forward sequences before queue admission; queue drops do not add to this count. |
| overflow | Valid forward records dropped because the ring was full. |
| emitted | Records drained in FIFO order. |

On normal EOF, records = malformed + stale + overflow + emitted. Missing
counts absent sequence values, not observed lines. Exit 0 means the stream
completed (even with reported drops); 1 means I/O failure; 2 means invalid
CLI arguments. The demo intentionally includes wraparound, a malformed
line, a duplicate, a gap, and an overflow.

### Compare overflow policies

```sh
/tmp/sensor-stream --demo
/tmp/sensor-stream --drop-oldest --demo
printf '0,18000,4\n1,19000,5\n2,20000,6\n' | /tmp/sensor-stream --drop-oldest 1 2
```

The default drops the incoming reading, retaining older queued readings for
continuity. With `--drop-oldest`, full-queue admission evicts the oldest
waiting reading, retaining the newest snapshot at the cost of losing earlier
history. Both preserve FIFO order among retained readings. In the demo the
default discards sequence 1, whereas drop-oldest discards 4294967294.
Both produce the same counter totals: each overflow discards exactly one
reading and sequence-gap accounting is independent of admission.

The automated suite compares each policy at capacities 1, 3 and 17 against a
seeded reference queue over 10,000 synthetic readings per combination. These
are deterministic ordering/accounting checks, not throughput benchmarks; no
hardware or real-time behavior is tested.

### End-to-end fault matrix

`sh test.sh` also runs a Python 3 oracle against the compiled command-line
program. The generator labels 1,002 synthetic input records before encoding
(the expected results do not depend on the C++ parser). The stream includes
wraparound, forward gaps, duplicates, backward and half-range sequences,
invalid fields, NUL bytes, 8 KiB oversized lines, mixed LF/CRLF and a valid
unterminated final reading. Four capacity/batch combinations per overflow
policy must match every emitted reading and all six counters, including
recovery after the final oversized line. This checks 8,016 inspections of a
fixed fixture, not independent experiments or hardware/serial timing.
