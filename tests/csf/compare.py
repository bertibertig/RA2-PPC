# RA2 PPC, GNU General Public License version 3 (LICENSE).
#
# Checks csf_test's output against an independent parse of the user's
# RA2.CSF (re/formats/csf.md): extracts ra2.csf from LANGUAGE.MIX with
# tools/ra2_mix.py into a temporary directory (never into the repository),
# parses it here and compares counts, digests and the looked-up strings.
# Prints only identifiers, counts, digests and the few strings asked for.
#
#   python3 -I compare.py CSF_TEST INSTALL_DIR LABEL...

import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def extract(install):
    tmp = tempfile.mkdtemp(prefix="ra2-csf-")
    subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "ra2_mix.py"), "extract",
                    os.path.join(install, "language.mix"), "ra2.csf", tmp],
                   check=True, stdout=subprocess.DEVNULL)
    path = os.path.join(tmp, "ra2.csf")
    with open(path, "rb") as f:
        data = f.read()
    os.remove(path)
    os.rmdir(tmp)
    return data


def clean(text):
    # Runs of spaces -> one; no space at the start, the end or next to a
    # newline or tab.
    text = re.sub(" +", " ", text)
    text = re.sub(" *([\n\t]) *", r"\1", text)
    if text.startswith(" "):
        text = text[1:]
    if text.endswith(" "):
        text = text[:-1]
    return text


def parse(data):
    magic, version, nlabels, nvalues, _unused, language = struct.unpack_from("<4sIIIII", data, 0)
    assert magic == b" FSC"
    pos = 24
    labels = []
    values = []
    while pos < len(data):
        tag, count, n = struct.unpack_from("<4sII", data, pos)
        assert tag == b" LBL"
        pos += 12
        name = data[pos:pos + n].decode("latin-1")
        pos += n
        labels.append((name, len(values), count))
        for _ in range(count):
            tag, length = struct.unpack_from("<4sI", data, pos)
            pos += 8
            raw = bytes(b ^ 0xFF for b in data[pos:pos + 2 * length])
            pos += 2 * length
            text = raw.decode("utf-16-le", errors="surrogatepass").split("\0")[0]
            extra = ""
            if tag == b"WRTS":
                (elen,) = struct.unpack_from("<I", data, pos)
                pos += 4
                extra = data[pos:pos + elen].decode("latin-1")
                pos += elen
            else:
                assert tag == b" RTS"
            values.append((clean(text), extra))
    return version, nlabels, nvalues, language, labels, values


def main():
    exe, install, wanted = sys.argv[1], sys.argv[2], sys.argv[3:]
    version, nlabels, nvalues, language, labels, values = parse(extract(install))
    # Also the first label with an extra value (WRTS: the speech file).
    wanted = wanted + [next(n for n, f, c in labels if c and values[f][1])]
    env = dict(os.environ, RA2_ROOT=install)
    out = subprocess.run([exe, os.path.join(install, "game.exe")] + wanted, env=env,
                         stdout=subprocess.PIPE, check=False).stdout
    lines = out.decode("utf-8", errors="replace").splitlines()
    got = {}
    for line in lines:
        key = line.split(" ", 1)[0]
        got.setdefault(key, []).append(line)
    print("\n".join(lines))

    failures = []

    def check(what, ok):
        print(("ok   " if ok else "FAIL ") + what)
        if not ok:
            failures.append(what)

    vh = hashlib.sha1()
    for i, (text, extra) in enumerate(values):
        vh.update(("%d\t%s\t%s\n" % (i, text, extra)).encode("utf-8", errors="surrogatepass"))
    nh = hashlib.sha1()
    for name in sorted(n.lower() for n, _, _ in labels):
        nh.update((name + "\n").encode("latin-1"))
    maxlen = max(len(n) for n, _, _ in labels)
    lowered = {}
    for name, first, _ in labels:
        lowered.setdefault(name.lower(), []).append(first)
    dups = sum(len(v) for v in lowered.values() if len(v) > 1)

    check("fatal before load", got.get("BEFORE", [""])[0] ==
          "BEFORE extra=0 text=***FATAL*** String Manager failed to initilaized properly")
    check("load %d labels %d values maxlabel %d language %d" % (nlabels, nvalues, maxlen, language),
          got.get("LOAD", [""])[0] == "LOAD 1 labels=%d values=%d maxlabel=%d language=%d loaded=1"
          % (nlabels, nvalues, maxlen, language if version >= 2 else 0))
    check("label count 4479", nlabels == 4479 and len(labels) == 4479)
    check("second LoadFile returns 1", got.get("RELOAD", [""])[0] == "RELOAD 1")
    check("values digest", got.get("VALUES", [""])[0] == "VALUES " + vh.hexdigest())
    check("sorted names digest", got.get("NAMES", [""])[0] == "NAMES " + nh.hexdigest())
    m = re.match(r"LOOKUP own=(\d+) dup=(\d+) missing=(\d+)", got.get("LOOKUP", [""])[0])
    check("every label found (%d share a name with another)" % dups,
          m is not None and int(m.group(3)) == 0 and int(m.group(1)) + int(m.group(2)) == nlabels
          and int(m.group(2)) <= dups)

    strs = got.get("STR", [])
    for label, line in zip(wanted, strs):
        match = [first for name, first, _ in labels if name.lower() == label.lower()]
        if match:
            candidates = ["STR %s extra=%s text=%s" % (label, values[f][1] or "-",
                                                       values[f][0].replace("\n", "\\n").replace("\t", "\\t"))
                          for f in match]
            check("lookup %s" % label, line in candidates)
        else:
            check("missing %s" % label, line == "STR %s extra=- text=MISSING:'%s'" % (label, label))
    check("all lookups printed", len(strs) == len(wanted))
    check("message box", got.get("MSGBOX", ["", ""])[0] ==
          "MSGBOX caption=\"Caption\" text=\"Text ��� ?\" type=16")
    check("unload", got.get("UNLOAD", [""])[0] == "UNLOAD loaded=0 labels=0")
    check("fatal after unload", got.get("AFTER", [""])[0] ==
          "AFTER text=***FATAL*** String Manager failed to initilaized properly")
    if failures:
        print("%d check(s) failed" % len(failures))
        return 1
    print("all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
