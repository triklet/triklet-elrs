#!/usr/bin/env python3
import os
import re
import sys

SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
sys.path.insert(0, os.path.join(SRC, 'triklet', 'scripts'))

from check_boundaries import PRIMITIVE, sources  # noqa: E402
from check_identity import code_lines, strip_comments  # noqa: E402

TREES = ['lib/TRIKLET', 'triklet/lib', 'triklet/app', 'triklet/platform/Ble', 'triklet/platform/Store',
         'triklet/platform/WifiPage', 'triklet/platform/Identity']

I1_WRITES = re.compile(
    r'\b(ChannelData\s*\[[^\]]*\]|connectionState|connectionHasModelMatch|teamraceHasModelMatch|LastValidPacket)'
    r'\s*(=(?!=)|\+\+|--|\+=|-=)')
I1_CALLS = re.compile(r'\b(LostConnection|sendImmediateRC|setFailsafe|attachInterrupt|setConnectionState)\s*\(')
I1_SETUP = re.compile(r'\bsetWifiUpdateMode\s*\(')
I1_SETUP_FILE = 'lib/TRIKLET/devTriklet.cpp'
I6_WRITES = re.compile(
    r'\b(nvs_set_\w+|nvs_erase_\w+|nvs_commit|nvs_flash_erase\w*|Preferences|EEPROM|LittleFS|SPIFFS'
    r'|esp_partition_(write|erase)\w*|(spi|esp)_flash_(write|erase)\w*)\b')
I6_WRITER = 'triklet/platform/Store/Store.cpp'
I6_GATE = re.compile(r'\bstoreWritesAllow\s*\(')
I6_GATE_FILES = {'triklet/platform/Store/Store.h', 'triklet/platform/Store/Store.cpp', 'lib/TRIKLET/devTriklet.cpp',
                 'lib/TRIKLET/TrikletSetup.cpp'}
I7_CALLS = re.compile(r'(?<![.>])\b(esp_restart|abort|assert|configASSERT|ESP_ERROR_CHECK)\s*\(|\bESP\.restart\s*\(')

PRIMITIVE_KEPT = {'lib/TRIKLET/TrikletMark.cpp': 'volatile'}

LOOP_ENTRIES = {
    'lib/TRIKLET/devTriklet.cpp': ['initialize', 'start', 'timeout', 'event', 'sampleChannels',
                                   'setupWindowUpdate', 'setupFeedbackPublish', 'trikletSavePending',
                                   'trikletSaveInWindow'],
}
I5_CALLS = re.compile(r'\b(delay|vTaskDelay|portMAX_DELAY|malloc|calloc|realloc)\b|\bnew\s+[A-Za-z_]')

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')
NIMBLE_HEADERS = re.compile(r'^(NimBLE\w*\.h|BleCentral\.h|os/endian\.h|host/\S+|nimble/\S+)$')
CRSF_HEADERS = re.compile(r'^(crsf_protocol\.h|OTA\.h|common\.h|TrikletBench\.h)$')


LIBRARY_TREES = ['triklet/lib', 'triklet/app', 'triklet/platform']
SHIM = 'lib/TRIKLET'
SHIM_INCLUDER = 'src/rx_main.cpp'
GUARD = re.compile(r'^#\s*if\s+defined\(USE_TRIKLET\)(\s*\|\|\s*defined\(UNIT_TEST\))?\s*$')
CONDITIONAL = re.compile(r'^#\s*(ifdef|ifndef|if|elif|else|endif)(?![A-Za-z_])')


def headers_under(trees):
    names = set()
    for tree in trees:
        for root, _, files in os.walk(os.path.join(SRC, tree)):
            names.update(f for f in files if f.endswith('.h'))
    return names


def stock_includes(lines):
    out, stack = [], []
    for line in lines:
        line = line.strip()
        m = CONDITIONAL.match(line)
        if m:
            word = m.group(1)
            if word in ('if', 'ifdef', 'ifndef'):
                stack.append('USE_TRIKLET' in line)
            elif word == 'endif' and stack:
                stack.pop()
            elif word in ('elif', 'else') and stack:
                stack[-1] = False
            continue
        inc = INCLUDE.match(line)
        if inc and not any(stack):
            out.append(inc.group(1))
    return out


def guard_findings(rel, lines):
    code = [(n, l.strip()) for n, l in enumerate(lines, 1) if l.strip()]
    for n, line in code:
        if INCLUDE.match(line):
            continue
        if not GUARD.match(line):
            return ['%s:%d: stock: body not inside a USE_TRIKLET guard' % (rel, n)]
        break
    else:
        return ['%s: stock: no USE_TRIKLET guard' % rel]
    depth, closed = 0, None
    for n, line in code:
        m = CONDITIONAL.match(line)
        if m and m.group(1) in ('if', 'ifdef', 'ifndef'):
            depth += 1
        elif m and m.group(1) == 'endif':
            depth -= 1
            if depth == 0 and closed is None:
                closed = n
    if closed != code[-1][0]:
        return ['%s:%d: stock: code after the USE_TRIKLET guard closes' % (rel, closed or 0)]
    return []


def stock_findings():
    library = headers_under(LIBRARY_TREES)
    shim = {}
    for root, dirs, files in os.walk(os.path.join(SRC, SHIM)):
        dirs[:] = [d for d in dirs if d not in ('checks', 'scripts')]
        for f in files:
            if f.endswith(('.h', '.cpp')):
                rel = os.path.relpath(os.path.join(root, f), SRC).replace(os.sep, '/')
                with open(os.path.join(SRC, rel), encoding='utf-8') as fh:
                    shim[rel] = strip_comments(fh.read())
    by_name = {os.path.basename(rel): rel for rel in shim if rel.endswith('.h')}
    findings, queue = [], []
    for rel, lines in sorted(shim.items()):
        if rel.endswith('.cpp'):
            findings += guard_findings(rel, lines)
            queue += [(h, rel) for h in stock_includes(lines)]
    for tree in ('src', 'lib'):
        for root, dirs, files in os.walk(os.path.join(SRC, tree)):
            if os.path.relpath(root, SRC).replace(os.sep, '/').startswith(SHIM):
                continue
            for f in files:
                if not f.endswith(('.h', '.cpp')):
                    continue
                rel = os.path.relpath(os.path.join(root, f), SRC).replace(os.sep, '/')
                with open(os.path.join(SRC, rel), encoding='utf-8', errors='replace') as fh:
                    lines = strip_comments(fh.read())
                if rel != SHIM_INCLUDER:
                    for m in filter(None, map(INCLUDE.match, lines)):
                        if os.path.basename(m.group(1)) in by_name:
                            findings.append('%s: stock: includes shim header %s' % (rel, m.group(1)))
                queue += [(h, rel) for h in stock_includes(lines) if h in by_name]
    seen = set()
    while queue:
        header, via = queue.pop()
        name = os.path.basename(header)
        if name in by_name:
            if name not in seen:
                seen.add(name)
                queue += [(h, by_name[name]) for h in stock_includes(shim[by_name[name]])]
        elif name in library:
            findings.append('%s: stock: reaches library header %s' % (via, header))
    return findings


def body_of(text, name):
    m = re.search(r'^(static\s+)?[\w:<>]+\s+' + re.escape(name) + r'\s*\([^)]*\)\s*\{', text, flags=re.M)
    if m is None:
        return None, 0
    depth, i = 1, m.end()
    while depth and i < len(text):
        depth += {'{': 1, '}': -1}.get(text[i], 0)
        i += 1
    return text[m.start():i], text.count('\n', 0, m.start())


def main():
    findings = []
    count = 0
    for rel in sources(SRC, TREES):
        count += 1
        with open(os.path.join(SRC, rel), encoding='utf-8') as f:
            raw = f.read()
        includes = [m.group(1) for m in map(INCLUDE.match, strip_comments(raw)) if m]
        nimble = [h for h in includes if NIMBLE_HEADERS.match(h)]
        crsf = [h for h in includes if CRSF_HEADERS.match(h)]
        if nimble and crsf:
            findings.append('%s: includes %s and %s' % (rel, nimble[0], crsf[0]))
        lines = code_lines(raw)
        shim = rel.startswith(SHIM + '/')
        for n, line in enumerate(lines, 1):
            for rule, pattern in (('I1', I1_WRITES), ('I1', I1_CALLS), ('I7', I7_CALLS)):
                m = pattern.search(line)
                if m:
                    findings.append('%s:%d: %s: %s' % (rel, n, rule, m.group(0).strip()))
            m = I1_SETUP.search(line)
            if m and rel != I1_SETUP_FILE:
                findings.append('%s:%d: I1: %s' % (rel, n, m.group(0).strip()))
            m = I6_WRITES.search(line)
            if m and rel != I6_WRITER:
                findings.append('%s:%d: I6: %s' % (rel, n, m.group(0).strip()))
            m = I6_GATE.search(line)
            if m and rel not in I6_GATE_FILES:
                findings.append('%s:%d: I6: %s' % (rel, n, m.group(0).strip()))
            if shim:
                for m in PRIMITIVE.finditer(line):
                    if PRIMITIVE_KEPT.get(rel) != m.group(0):
                        findings.append('%s:%d: tasks: %s' % (rel, n, m.group(0)))
        text = '\n'.join(lines)
        for entry in LOOP_ENTRIES.get(rel, []):
            body, first = body_of(text, entry)
            if body is None:
                findings.append('%s: I5: entry point %s() not found' % (rel, entry))
                continue
            for n, line in enumerate(body.split('\n'), first + 1):
                m = I5_CALLS.search(line)
                if m:
                    findings.append('%s:%d: I5: %s() %s' % (rel, n, entry, m.group(0).strip()))
    findings += stock_findings()
    for f in findings:
        print(f)
    print('check_invariants: %d files, %d finding(s)' % (count, len(findings)))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
