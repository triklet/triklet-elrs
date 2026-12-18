#!/usr/bin/env python3
import os
import subprocess
import sys

SHIM = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.dirname(os.path.dirname(SHIM))
REPO = os.path.dirname(SRC)

ARGS = [os.path.join(SRC, 'triklet', 'scripts', 'gen_web.py'),
        '--product', 'receiver',
        '--licence', os.path.join(REPO, 'LICENSE'),
        '--out', os.path.join(SHIM, 'generated', 'TrikletWebAssets.h')]

if __name__ == '__main__':
    sys.exit(subprocess.call([sys.executable] + ARGS + sys.argv[1:]))
