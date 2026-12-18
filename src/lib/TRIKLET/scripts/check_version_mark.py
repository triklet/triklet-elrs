#!/usr/bin/env python3
"""Check a release image's version marks before it is published.

The image's version string (options.cpp's version[], and devWIFI.cpp's copy,
which must agree) must read "<ExpressLRS version>-triklet-<x.y[.z]>" and fit
the version field, and the CRSF device info's mark (TrikletMark.cpp, after
its "TKHW" tag) must carry the same triklet version. With --tag, the version
string must be that tag.

usage: check_version_mark.py firmware.bin [--tag 4.1.0-triklet-0.1]
Exits 1 on any finding.
"""

import argparse
import re
import sys

from triklet_tag import parts

VERSION = re.compile(rb"(\d+\.\d+\.\d+-triklet-\d+\.\d+(?:\.\d+)?)\x00")
MARK = re.compile(rb"TKHWT(...)", re.S)
MAX_VERSION_CHARS = 20


def findings(image, tag=None):
    out = []
    versions = sorted(set(VERSION.findall(image)))
    marks = MARK.findall(image)
    if not versions:
        out.append("version string: none found")
    elif len(versions) > 1:
        out.append("version strings differ: %s" % b", ".join(versions).decode())
    if len(marks) != 1:
        out.append("CRSF mark: %d found, want 1" % len(marks))
    if out:
        return out
    version = versions[0].decode()
    mark = tuple(marks[0])
    if len(version) > MAX_VERSION_CHARS:
        out.append("version string %s: %d characters, at most %d" % (version, len(version), MAX_VERSION_CHARS))
    if parts(version) != mark:
        out.append("version string %s, CRSF mark %d.%d.%d" % ((version,) + mark))
    if tag is not None and version != tag:
        out.append("version string %s, release tag %s" % (version, tag))
    return out


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("image")
    p.add_argument("--tag")
    a = p.parse_args(argv)
    with open(a.image, "rb") as f:
        found = findings(f.read(), a.tag)
    for line in found:
        print(line)
    print("check_version_mark: %s, %d finding(s)" % (a.image, len(found)))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
