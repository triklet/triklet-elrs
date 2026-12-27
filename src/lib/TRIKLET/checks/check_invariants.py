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
I1_ENTER = re.compile(r'\bacts_\.enterWifi\s*\(')
I1_ENTER_FILE = 'lib/TRIKLET/TrikletRxLoop.cpp'
I1_ENTER_ENTRY = 'TrikletRxLoop::windowUpdate'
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
    'lib/TRIKLET/devTriklet.cpp': ['initialize', 'start', 'timeout', 'event', 'sampleChannels', 'rxFacts',
                                   'enterWifi', 'windowClosed', 'commitSettings', 'configSaved',
                                   'publishOutcome', 'trikletSaveCommand', 'trikletSavePending',
                                   'trikletSaveInWindow'],
    'lib/TRIKLET/TrikletMspLink.cpp': ['TrikletMspLink::pump', 'TrikletMspLink::handleRaw',
                                       'TrikletMspLink::handleMessage', 'TrikletMspLink::deliver'],
}
LOOP_FILES = {'lib/TRIKLET/TrikletRxLoop.cpp', 'lib/TRIKLET/TrikletLuaFolder.cpp'}
I5_CALLS = re.compile(r'\b(delay|vTaskDelay|portMAX_DELAY|rtosSleepMs|rtosPark|malloc|calloc|realloc)\b'
                      r'|\bnew\s+[A-Za-z_]')
I5_CALL = re.compile(r'(?<![\w.>:])([A-Za-z_]\w*)\s*\(')
I5_MEMBER_CALL = re.compile(r'\b([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)\s*\(')
I5_OBJECT = re.compile(r'^static\s+(?:const\s+)?([A-Z]\w*)\s+(\w+)\s*(?:\(([^)]*)\)|=\s*\{([^}]*)\})\s*;', re.M)
I5_EXEMPT = {('lib/TRIKLET/devTriklet.cpp', 'event'): {'stopper.stop'}}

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


def block_end(text, i):
    depth = 1
    while depth and i < len(text):
        depth += {'{': 1, '}': -1}.get(text[i], 0)
        i += 1
    return i


def body_of(text, name):
    m = re.search(r'^(static\s+)?[\w:<>]+\s+' + re.escape(name) + r'\s*\([^)]*\)\s*\{', text, flags=re.M)
    if m is None:
        return None, 0
    return text[m.start():block_end(text, m.end())], text.count('\n', 0, m.start())


CONFIG_WINDOW = 'CheckConfigChangePending'
WINDOW_OPENERS = {'config.IsModified()', 'trikletSavePending()'}
WINDOW_GUARD = '!InBindingMode'


def depths(text):
    out, depth = [], 0
    for c in text:
        depth += {'(': 1, ')': -1}.get(c, 0)
        out.append(depth)
    return out


def top_level(text, op):
    text = re.sub(r'\s+', '', text)
    cuts = [i for i, d in enumerate(depths(text)) if d == 0 and text.startswith(op, i)]
    parts = [text[a:b] for a, b in zip([0] + [i + len(op) for i in cuts], cuts + [len(text)])]
    out = []
    for part in parts:
        while part.startswith('(') and 0 not in depths(part)[:-1]:
            part = part[1:-1]
        out.append(part)
    return out


def window_condition(cond):
    terms = top_level(cond, '&&')
    return WINDOW_GUARD in terms and any(WINDOW_OPENERS <= set(top_level(t, '||')) for t in terms)


WINDOW_STEPS = ('LostConnection(false)', 'trikletSaveInWindow()', 'Radio.RXnb()')


def unconditional(block, at):
    before = block[:at]
    return before.count('{') == before.count('}') and before.rstrip()[-1:] in ('', ';', '}')


def window_findings():
    with open(os.path.join(SRC, SHIM_INCLUDER), encoding='utf-8', errors='replace') as f:
        body, _ = body_of('\n'.join(code_lines(f.read())), CONFIG_WINDOW)
    if body is None:
        return ['%s: I8: %s() not found' % (SHIM_INCLUDER, CONFIG_WINDOW)]
    cond = re.search(r'\bif\s*\((.*?)\)\s*\{', body, flags=re.S)
    if cond is None or not window_condition(cond.group(1)):
        return ['%s: I8: the window\'s condition is not (config.IsModified() || trikletSavePending())'
                ' && !InBindingMode' % SHIM_INCLUDER]
    block = body[cond.end():block_end(body, cond.end()) - 1]
    at = [block.find(step) for step in WINDOW_STEPS]
    if -1 in at or at != sorted(at):
        return ['%s: I8: the window\'s block does not run %s in order' % (SHIM_INCLUDER, ', '.join(WINDOW_STEPS))]
    nested = [step for step, i in zip(WINDOW_STEPS, at) if not unconditional(block, i)]
    if nested:
        return ['%s: I8: the window\'s block runs %s conditionally' % (SHIM_INCLUDER, ', '.join(nested))]
    return []


def shim_body(texts, rel, name):
    for where in [rel] + sorted(texts):
        body, first = body_of(texts[where], name)
        if body is not None:
            return where, body, first
    return None


def reached(texts, rel, body, skip):
    objects = {m.group(2): m for m in I5_OBJECT.finditer(texts[rel])}
    out = []
    for m in I5_MEMBER_CALL.finditer(body):
        call = '%s.%s' % (m.group(1), m.group(2))
        obj = objects.get(m.group(1))
        if call in skip or obj is None:
            continue
        out.append('%s::%s' % (obj.group(1), m.group(2)))
        for arg in re.findall(r'\w+', obj.group(3) or ''):
            table = objects.get(arg)
            if table is not None and table.group(4) is not None:
                out += re.findall(r'\w+', table.group(4))
    out += [m.group(1) for m in I5_CALL.finditer(body)]
    found = [shim_body(texts, rel, name) for name in out]
    return [(where, b, first) for where, b, first in filter(None, found)]


def loop_entry_findings(texts):
    findings, flagged = [], set()
    for rel, entries in LOOP_ENTRIES.items():
        for entry in entries:
            body, first = body_of(texts[rel], entry)
            if body is None:
                findings.append('%s: I5: entry point %s() not found' % (rel, entry))
                continue
            skip = I5_EXEMPT.get((rel, entry), set())
            for call in sorted(skip):
                if re.sub(r'\s+', '', body).count(call + '(') != 1:
                    findings.append('%s: I5: exempt call %s() not once in %s()' % (rel, call, entry))
            queue, seen = [(rel, body, first)], set()
            while queue:
                where, b, at = queue.pop()
                if (where, at) in seen:
                    continue
                seen.add((where, at))
                for n, line in enumerate(b.split('\n'), at + 1):
                    m = I5_CALLS.search(line)
                    if m and (where, n) not in flagged:
                        flagged.add((where, n))
                        findings.append('%s:%d: I5: %s() reaches %s' % (where, n, entry, m.group(0).strip()))
                queue += reached(texts, where, b, skip if where == rel and at == first else set())
    return findings


def main():
    findings = []
    texts = {}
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
            if rel in LOOP_FILES:
                m = I5_CALLS.search(line)
                if m:
                    findings.append('%s:%d: I5: %s' % (rel, n, m.group(0).strip()))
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
        if shim:
            texts[rel] = text
        if rel == I1_ENTER_FILE:
            body, _ = body_of(text, I1_ENTER_ENTRY)
            if len(I1_ENTER.findall(text)) != len(I1_ENTER.findall(body or '')):
                findings.append('%s: I1: enterWifi() outside %s()' % (rel, I1_ENTER_ENTRY))
    findings += loop_entry_findings(texts)
    findings += window_findings()
    findings += stock_findings()
    for f in findings:
        print(f)
    print('check_invariants: %d files, %d finding(s)' % (count, len(findings)))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
