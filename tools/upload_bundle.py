#!/usr/bin/env python3
"""Uploads the game data of a built bundle into Red Alert 2's folder on the PowerBook.

    python3 tools/upload_bundle.py [--bundle "retro68/build-german-debug/RA2PPC Bundle"]
                                   [--target TARGET] [--only DIR ...]

Goes through macdbg (MacDbgAgent): target and Mac folder are the macdbg
project `ra2` (~/.config/macdbg/targets.json, never the repo). Files
whose remote size already matches are skipped, so an interrupted upload
resumes. The app itself is not uploaded (macdbg project_run/autotest brings
it). Names longer than 31 characters get their HFS short name
(tools/hfs_name.py), which the platform layer looks for.
"""

import argparse
import ftplib
import os
import posixpath
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hfs_name import hfs_name  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MACDBG_HOME = os.path.expanduser(os.environ.get("MACDBG_HOME", "~/Coding/macppc-debug-interface"))
sys.path.insert(0, MACDBG_HOME)
from macdbg import config, ops  # noqa: E402

PROJECT = "ra2"
SKIP = {"RA2PPC.bin", "RA2PPC"}


def remote_sizes(agent, directory):
    """name -> size (None for folders) of a remote directory, or None if missing."""
    try:
        return {e.name: (None if e.is_dir else e.size) for e in agent.list(directory)}
    except ftplib.error_perm:
        return None


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--bundle", default=os.path.join(ROOT, "retro68/build-german-debug/RA2PPC Bundle"))
    parser.add_argument("--target", "--machine", dest="target", default=None)
    parser.add_argument("--only", nargs="*", help="top-level entries to upload (default: all)")
    parser.add_argument("--project", default=PROJECT, help="macdbg project (default ra2; Phase 9: ra2-yuri, ra2-en)")
    parser.add_argument("--share", metavar="MACDIR",
                        help="a Mac folder that already holds some of the data (the German one): a top-level "
                             "file of the same name and size there gets a Finder alias instead of a copy "
                             "(the platform layer resolves aliases, Platform/win32_file.c)")
    args = parser.parse_args()
    PROJECT_ID = args.project
    project = config.project(PROJECT_ID)
    if not project.get("mac_dir"):
        sys.exit(f"macdbg project {PROJECT_ID} has no mac_dir yet "
                 f"(python3 -m macdbg project_edit --name {PROJECT_ID} --mac-dir '/Volume/Folder')")
    target = config.target(args.target or project["target"])
    sent = skipped = long_names = aliased = 0
    total = 0
    start = time.time()
    with ops.agent(target) as agent:
        agent.root = ""
        shared = remote_sizes(agent, args.share) or {} if args.share else {}
        for directory, folders, files in os.walk(args.bundle):
            folders.sort()
            relative = os.path.relpath(directory, args.bundle)
            relative = "" if relative == "." else relative.replace(os.sep, "/")
            top = relative.split("/")[0] if relative else None
            if args.only and top is not None and top not in args.only:
                folders[:] = []
                continue
            remote = "/".join(hfs_name(part) for part in relative.split("/")) if relative else ""
            remote = posixpath.join(project["mac_dir"], remote) if remote else project["mac_dir"]
            sizes = remote_sizes(agent, remote)
            if sizes is None:
                agent.mkdir(remote)
                sizes = {}
            for name in sorted(files):
                if not relative and (name in SKIP or (args.only and name not in args.only)):
                    continue
                path = os.path.join(directory, name)
                size = os.path.getsize(path)
                target_name = hfs_name(name)
                long_names += target_name != name
                if sizes.get(target_name) == size:
                    skipped += 1
                    continue
                # Only the game's archives and map packs are shared; the
                # port's files, the INIs and saves stay the folder's own.
                shareable = name.lower().endswith((".mix", ".mmx", ".yro"))
                if not relative and shareable and shared.get(target_name) == size:
                    if target_name not in sizes:
                        ops.make_alias(agent, posixpath.join(args.share, target_name),
                                       posixpath.join(remote, target_name))
                        print("alias  %s -> %s" % (target_name, args.share), flush=True)
                        aliased += 1
                    else:
                        skipped += 1
                    continue
                with open(path, "rb") as handle:
                    agent.put(handle.read(), posixpath.join(remote, target_name))
                sent += 1
                total += size
                elapsed = time.time() - start
                print("%6d sent  %7.1f MB  %5.2f MB/s  %s/%s" % (sent, total / 1e6, total / 1e6 / max(elapsed, 0.1),
                                                                relative, name), flush=True)
    print("done: %d sent (%.1f MB), %d aliases, %d already there, %d under HFS short names" % (
        sent, total / 1e6, aliased, skipped, long_names))


if __name__ == "__main__":
    main()
