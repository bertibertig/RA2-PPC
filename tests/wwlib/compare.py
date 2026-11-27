# RA2 PPC, GNU General Public License version 3 (LICENSE).
"""Compare the WWLib host test (wwlib_test) with tools/ra2_mix.py.

    python3 -I tests/wwlib/compare.py WWLIB_TEST INSTALL_DIR

Both sides read the user's install; only counts, IDs, sizes, SHA-1s and
[General] numbers are printed, never content or file names.
"""

import hashlib
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import ra2_mix  # noqa: E402

SAMPLE_PER_ARCHIVE = 8


def find_file(directory, name):
    for entry in os.listdir(directory):
        if entry.lower() == name.lower():
            return os.path.join(directory, entry)
    raise SystemExit("%s not in %s" % (name, directory))


def list_digest(mix):
    sha = hashlib.sha1()
    for e in sorted(mix.entries, key=lambda e: e.id):
        sha.update(b"%08X %d %d\n" % (e.id, e.offset, e.size))
    return sha.hexdigest()


def ini_reference(data):
    """Section count and [General] of INIClass::Load (normal mode): a
    section counts when it has at least one valid entry; the last line
    without a newline is dropped."""
    text = data.decode("latin-1").replace("\r", "")
    lines = text.split("\n")[:-1]

    def header(line):
        s = line.lstrip("".join(chr(c) for c in range(1, 33)))
        return s.startswith("[") and "]" in s

    sections, general, current, valid = 0, {}, None, False
    for line in lines + ["[]"]:
        line = line[:511]
        if header(line):
            if current is not None and valid:
                sections += 1
            current = line.strip()[1:].split("]")[0]
            valid = False
            continue
        if current is None:
            continue
        body = line.split(";")[0].strip() if ";" in line else line
        if not body or body[0] in ";=" or "=" not in body:
            continue
        key, value = body.split("=", 1)
        key, value = key.strip(), value.strip()
        if key and value:
            valid = True
            if current == "General":
                general.setdefault(key, value)
    return sections, general


def main():
    exe, install = sys.argv[1], sys.argv[2]
    ra2 = find_file(install, "ra2.mix")
    language = find_file(install, "language.mix")
    archives = {
        "language.mix": ra2_mix.open_archive(language),
        "ra2.mix": ra2_mix.open_archive(ra2),
        "local.mix": ra2_mix.open_archive(ra2 + "::local.mix"),
    }
    sample = []
    expected_files = {}
    for label, mix in archives.items():
        named = sorted((e for e in mix.entries if e.name), key=lambda e: e.id)
        step = max(1, len(named) // SAMPLE_PER_ARCHIVE)
        picks = named[::step][:SAMPLE_PER_ARCHIVE]
        for e in picks:
            if e.name.lower() not in [n.lower() for n in sample]:
                sample.append(e.name)
                expected_files[e.id] = (e.size, hashlib.sha1(mix.read(e)).hexdigest())
    rules = archives["local.mix"].find("rules.ini")
    if rules.name and rules.name.lower() not in [n.lower() for n in sample]:
        sample.append(rules.name)
        expected_files[rules.id] = (rules.size, hashlib.sha1(archives["local.mix"].read(rules)).hexdigest())
    sections, general = ini_reference(archives["local.mix"].read(rules))

    env = dict(os.environ, RA2_ROOT=install)
    out = subprocess.run([exe, os.path.join(install, "game.exe")] + sample, env=env,
                         capture_output=True, text=True, timeout=600)
    if out.returncode != 0:
        print("wwlib_test failed (%d): %s" % (out.returncode, out.stderr.strip()[:200]))
        return 1
    failures = 0
    checks = 0
    for line in out.stdout.splitlines():
        f = line.split()
        if f[0] == "KEY":
            print(line)
        elif f[0] == "LIST":
            mix = archives[f[1]]
            exp = (str(mix.count), "enc" if mix.encrypted else "plain",
                   "digest" if mix.has_checksum else "nodigest", list_digest(mix))
            ok = tuple(f[2:6]) == exp
            checks += 1
            failures += not ok
            print("%s %s: %s files, %s, %s, index %s" % ("ok  " if ok else "FAIL", f[1], f[2], f[3], f[4],
                                                         "same" if f[5] == exp[3] else "differs"))
        elif f[0] == "FILE":
            id_ = int(f[1], 16)
            exp = expected_files.get(id_)
            ok = exp is not None and len(f) >= 6 and int(f[2]) == exp[0] and int(f[3]) == exp[0] \
                and f[4] == exp[1]
            checks += 1
            failures += not ok
            print("%s file %08X size %s sha1 %s (%s)" % ("ok  " if ok else "FAIL", id_, f[2],
                                                        f[4][:12] if len(f) > 4 else "-", f[5] if len(f) > 5 else "-"))
        elif f[0] == "RULES":
            got = int(f[3].split("=")[1])
            ok = f[2] == "load=1" and got == sections
            checks += 1
            failures += not ok
            print("%s rules.ini (%s): %s %s, reference sections=%d" % ("ok  " if ok else "FAIL", f[1], f[2], f[3], sections))
        elif f[0] == "GENERAL":
            key = f[1]
            present = f[2] == "present=1"
            ok = present == (key in general)
            if present:
                v = general[key]
                ok = ok and int(f[5].split("=")[1]) == len(v[:127].strip())
            checks += 1
            failures += not ok
            print("%s [General] %s %s %s %s" % ("ok  " if ok else "FAIL", key, f[2], f[3], f[4]))
        elif f[0] == "CACHE":
            ok = f[2] == "1"
            checks += 1
            failures += not ok
            print("%s cache %s" % ("ok  " if ok else "FAIL", f[1]))
        else:
            print("? " + line[:80])
    print("wwlib mix/ini: %d checks, %d failures" % (checks, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
