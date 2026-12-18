import re

SUFFIX = re.compile(r"-triklet-(\d+)\.(\d+)(?:\.(\d+))?$")


def parts(tag):
    m = SUFFIX.search(tag)
    if m is None:
        return (0, 0, 0)
    found = (int(m.group(1)), int(m.group(2)), int(m.group(3) or 0))
    if any(p > 255 for p in found):
        raise ValueError("triklet version part over 255 in tag " + tag)
    return found
