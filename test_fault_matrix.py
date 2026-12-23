"""Independent CLI oracle for pre-labelled synthetic input; no hardware involved."""
import collections
import random
import subprocess
import sys


def fixture():
    rng = random.Random(0xA11CE)
    seq = 0xFFFFFFFB
    rows = []
    # The generator assigns truth before encoding; it never parses the wire.
    for i in range(1000):
        kind = rng.choice(('forward', 'forward', 'forward', 'gap', 'duplicate',
                           'backward', 'half', 'malformed')) if i else 'forward'
        temp = rng.randint(-50000, 100000)
        pm = rng.randint(0, 2000)
        missing = 0
        if kind in ('forward', 'gap'):
            distance = 0 if not i else (rng.randrange(2, 6) if kind == 'gap' else 1)
            seq = (seq + distance) % (1 << 32)
            missing = max(0, distance - 1)
            reading = (seq, temp, pm)
            truth = 'forward'
            wire = ','.join(map(str, reading)).encode()
        elif kind == 'malformed':
            truth, reading = 'malformed', None
            wire = rng.choice((b'', b'1,,0', b'1,100001,1', b'1,0,2001',
                               b'1,0,0\x00', b'9' * 8192, b'4294967296,0,0'))
        else:
            offset = {'duplicate': 0, 'backward': -1, 'half': 1 << 31}[kind]
            reading = ((seq + offset) % (1 << 32), temp, pm)
            truth = 'stale'
            wire = ','.join(map(str, reading)).encode()
        rows.append((wire, truth, reading, missing))
    # A valid, unterminated final record must recover after an oversized line.
    rows.append((b'7' * 8192, 'malformed', None, 0))
    reading = ((seq + 1) % (1 << 32), -50000, 2000)
    rows.append((','.join(map(str, reading)).encode(), 'forward', reading, 0))
    payload = b''.join(wire + (b'\r\n' if i % 3 == 0 else b'\n')
                       for i, (wire, _, _, _) in enumerate(rows[:-1])) + rows[-1][0]
    return rows, payload


def oracle(rows, capacity, batch, oldest):
    waiting = collections.deque()
    emitted = []
    counts = dict(records=0, malformed=0, stale=0, missing=0, overflow=0, emitted=0)
    for _, truth, reading, missing in rows:
        counts['records'] += 1
        if truth == 'forward':
            counts['missing'] += missing
            if len(waiting) < capacity:
                waiting.append(reading)
            else:
                counts['overflow'] += 1
                if oldest:
                    waiting.popleft()
                    waiting.append(reading)
        else:
            counts[truth] += 1
        if counts['records'] % batch == 0:
            emitted.extend(waiting)
            waiting.clear()
    emitted.extend(waiting)
    counts['emitted'] = len(emitted)
    assert counts['records'] == sum(counts[k] for k in ('malformed', 'stale', 'overflow', 'emitted'))
    return emitted, counts


def main(binary):
    rows, payload = fixture()
    for oldest in (False, True):
        for capacity, batch in ((1, 2), (3, 17), (17, 5), (64, 64)):
            args = [binary] + (['--drop-oldest'] if oldest else []) + [str(capacity), str(batch)]
            result = subprocess.run(args, input=payload, capture_output=True, timeout=10, check=True)
            assert not result.stderr
            lines = result.stdout.decode('ascii').splitlines()
            assert lines[:2] == ['source=input stream (demo schema; provenance unverified)', 'seq,temp_millic,pm25_ug_m3']
            actual = [tuple(map(int, line.split(','))) for line in lines[2:-1]]
            summary = {key: int(value) for key, value in (part.split('=') for part in lines[-1].split())}
            expected, counts = oracle(rows, capacity, batch, oldest)
            assert actual == expected, (oldest, capacity, batch, 'reading mismatch')
            assert summary == counts, (oldest, capacity, batch, summary, counts)
    print(f'Fault matrix: {len(rows)} labelled records x 8 configurations; exact outputs and counters matched.')


if __name__ == '__main__':
    main(sys.argv[1])
