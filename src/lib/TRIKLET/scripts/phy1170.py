import hashlib

Import("env")  # noqa: F821

FRAMEWORK = "3.20017."
ARCHIVES = {
    "esp32c3": {
        "libphy.a": "6eac9500bd98e111d128aea0f8899618e90bbe77a0908969a7d86cafa5d10594",
        "libbtbb.a": "9c43b148971747d9d69dd45b810304c2aa2fb1927fa937b2d4ba6df629af4ff4",
    },
    "esp32s3": {
        "libphy.a": "26f926c8550d7feebc3b50b77cd084c2fc3ecc0f458cc075c8a2005fe7b8d72c",
        "libbtbb.a": "9bef8c617f6c5278cab9c9a87ce6a613be2641164ed62454915a9a4ed396ce59",
    },
}

mcu = env.BoardConfig().get("build.mcu")  # noqa: F821
if mcu in ARCHIVES:
    version = str(env.PioPlatform().get_package_version("framework-arduinoespressif32"))  # noqa: F821
    if not version.startswith(FRAMEWORK):
        raise SystemExit("phy1170.py: framework %s, the archives are for %s*" % (version, FRAMEWORK))

    here = env.subst("$PROJECT_DIR/lib/TRIKLET/phy1170/%s" % mcu)  # noqa: F821
    for name, sha in ARCHIVES[mcu].items():
        with open("%s/%s" % (here, name), "rb") as f:
            if hashlib.sha256(f.read()).hexdigest() != sha:
                raise SystemExit("phy1170.py: phy1170/%s/%s is not the archive README.md names" % (mcu, name))

    env.Prepend(LIBPATH=[here])  # noqa: F821
