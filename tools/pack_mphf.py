from pathlib import Path
from struct import pack, unpack, calcsize
import sys

FNV_PRIME = 0x01000193
FNV_BASIS = 0x811c9dc5
MPHF_SLACK = 1.2
MPHF_ATTEMPTS = 10_000
MPHF_INDEX_TYPE = 'H'
MPHF_ALIGN = 2
(MPHF_INDEX_SENTINEL,) = unpack(MPHF_INDEX_TYPE, b'\xFF' * calcsize(MPHF_INDEX_TYPE))

def fnv1a(path: str, tweak: int = 0) -> int:
    hash_ret = FNV_BASIS
    for c in path:
        hash_ret ^= ord(c)
        hash_ret &= 0xFFFFFFFF
        hash_ret += tweak
        hash_ret &= 0xFFFFFFFF
        hash_ret *= FNV_PRIME
        hash_ret &= 0xFFFFFFFF
    return hash_ret


def slack(size: int) -> int:
    return max(int(size * MPHF_SLACK), size + 1)


def build_mphf(paths: list[str]) -> tuple[int, list[int], list[int], list[str]]:
    done = False
    seed = -1
    displacements = [MPHF_INDEX_SENTINEL] * len(paths)
    ranks = [0] * slack(len(paths))
    reordered = [""] * len(paths)

    while not done:
        seed += 1
        failed = False
        buckets = {}
        for p in paths:
            k = fnv1a(p, seed) % len(paths)
            if k not in buckets: buckets[k] = []
            buckets[k].append(p)
        buckets_sorted = sorted(buckets.items(), key=lambda x: len(x[1]), reverse=True)
        occupied_slots = [False] * slack(len(paths))

        for (bucket_key, bucket) in buckets_sorted:
            bucket_tweak = -1
            found = False

            for attempt in range(MPHF_ATTEMPTS):
                bucket_tweak += 1
                slots = [fnv1a(p, bucket_tweak) % slack(len(paths)) for p in bucket]
                if any(occupied_slots[p] for p in slots) or len(set(slots)) != len(slots):
                    continue

                displacements[bucket_key] = bucket_tweak
                for slot in slots:
                    occupied_slots[slot] = True
                found = True
                break

            if not found:
                failed = True
                displacements = [MPHF_INDEX_SENTINEL] * len(paths)
                break

        if not failed:
            done = True
            count = 0
            for i in range(slack(len(paths))):
                if occupied_slots[i]:
                    ranks[i] = count
                    count += 1
                else:
                    ranks[i] = MPHF_INDEX_SENTINEL

    for p in paths:
        bucket = fnv1a(p, seed) % len(paths)
        tweak = displacements[bucket]
        slot = fnv1a(p, tweak) % slack(len(paths))
        index = ranks[slot]
        reordered[index] = p

    return seed, displacements, ranks, reordered

def main(in_dir: Path, out_file: Path, prefix: str):
    out_file.parent.mkdir(parents=True, exist_ok=True)
    paths = []
    for path in in_dir.rglob("*"):
        if str(path).endswith(".gitkeep"): continue
        # if not path.is_file(): continue
        rel = path.relative_to(in_dir)
        paths.append(rel)
    seed, displacements, ranks, paths = build_mphf([prefix + str(path) for path in paths])
    header = pack('<IIf', len(paths), seed, MPHF_SLACK)

    disp_bytes = pack(f'<{len(paths)}{MPHF_INDEX_TYPE}', *displacements)
    ranks_bytes = pack(f'<{len(ranks)}{MPHF_INDEX_TYPE}', *ranks)
    ranks_filler = MPHF_ALIGN - ((len(header) + len(disp_bytes)) % MPHF_ALIGN)

    if ranks_filler == MPHF_ALIGN: ranks_filler = 0
    data_filler = 4 - ((len(header) + len(disp_bytes) + ranks_filler + len(ranks_bytes)) % 4)
    if data_filler == 4: data_filler = 0
    buffer = header + disp_bytes
    if ranks_filler != 0:
        buffer += bytes([0] * ranks_filler)
    buffer += ranks_bytes
    if data_filler != 0:
        buffer += bytes([0] * data_filler)
    entries_size = 16 * len(paths)
    data_offset = len(buffer) + entries_size
    data_bytes = b""
    for p in map(lambda p: in_dir / p.lstrip(prefix), paths):
        if p.is_dir():
            entries = [f.relative_to(in_dir) for f in p.glob('*')]
            data = pack(f'<{len(entries)}{MPHF_INDEX_TYPE}', *sorted(paths.index(prefix + str(e)) for e in entries))
        else:
            data = p.name.encode() + b"\0" + p.read_bytes()
        buffer += pack('<IIB7x', len(data), data_offset, p.is_dir())
        data_bytes += data
        data_offset += len(data)
    buffer += data_bytes
    out_file.write_bytes(buffer)

if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]), sys.argv[3])
