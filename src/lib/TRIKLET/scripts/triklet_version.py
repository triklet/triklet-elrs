import os
import subprocess
import sys

Import("env")  # noqa: F821

sys.path.insert(0, os.path.join(env["PROJECT_DIR"], "lib", "TRIKLET", "scripts"))  # noqa: F821
from triklet_tag import parts  # noqa: E402


def release_tag():
    try:
        out = subprocess.check_output(["git", "describe", "--tags", "--exact-match"],
                                      cwd=env["PROJECT_DIR"], stderr=subprocess.DEVNULL)  # noqa: F821
        return out.decode().strip()
    except Exception:
        return ""


major, minor, patch = parts(release_tag())
env.Append(CPPDEFINES=[("TRIKLET_VERSION_MAJOR", major), ("TRIKLET_VERSION_MINOR", minor),  # noqa: F821
                       ("TRIKLET_VERSION_PATCH", patch)])
