"""RA2 PPC: compares bink_test's decode with FFmpeg's (tests/bink/run.sh).

    python3 -I compare.py OURS.yuv REF.yuv WIDTH HEIGHT OURS.pcm REF.pcm
"""
import array
import math
import sys


def main(ours_yuv, ref_yuv, width, height, ours_pcm, ref_pcm):
    width, height = int(width), int(height)
    size = width * height + 2 * ((width + 1) // 2) * ((height + 1) // 2)
    a = open(ours_yuv, 'rb').read()
    b = open(ref_yuv, 'rb').read()
    frames = min(len(a), len(b)) // size
    worst = 0
    differing = 0
    for f in range(frames):
        x = a[f * size:(f + 1) * size]
        y = b[f * size:(f + 1) * size]
        if x != y:
            differing += 1
            worst = max(worst, max(abs(p - q) for p, q in zip(x, y)))
    print(f"video: {frames} frames ({len(a) // size} ours, {len(b) // size} FFmpeg), "
          f"{differing} differ, largest difference {worst}")
    ok = frames > 0 and differing == 0 and len(a) // size == len(b) // size

    pa = array.array('h', open(ours_pcm, 'rb').read())
    pb = array.array('h', open(ref_pcm, 'rb').read())
    if sys.byteorder != 'little':
        pa.byteswap()
        pb.byteswap()
    n = min(len(pa), len(pb))
    if n:
        err = sum((pa[i] - pb[i]) ** 2 for i in range(n)) / n
        sig = sum(pb[i] ** 2 for i in range(n)) / n or 1
        peak = max(abs(pa[i] - pb[i]) for i in range(n))
        snr = 10 * math.log10(sig / err) if err else float('inf')
        print(f"audio: {len(pa)} samples ours, {len(pb)} FFmpeg; SNR {snr:.1f} dB, largest difference {peak}")
        ok = ok and snr > 60 and abs(len(pa) - len(pb)) <= 4096
    else:
        print(f"audio: {len(pa)} samples ours, {len(pb)} FFmpeg")
        ok = ok and len(pa) == len(pb)
    print("PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
