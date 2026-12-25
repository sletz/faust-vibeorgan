#!/usr/bin/env python3
"""The library dsp/pipeorgan.lib against the conventions of the Faust libraries
(https://faustlibraries.grame.fr/contributing/; script from faust-violin): every public symbol has a documentation block
with a description, a Usage and a Test, and a license; every Usage compiles, with the inputs and
the outputs it shows; every Example compiles; every Test compiles, and renders finite and not silent. A function that is
not said to be "faust-rs only" also compiles with the C++ faust compiler.

  python3 scripts/check_lib.py           check, and the two generated files are up to date
  python3 scripts/check_lib.py --write   rewrite them: docs/pipeorgan.md and tests/pipeorgan_tests.dsp

FAUSTRS, FAUSTPROBE, FAUST: the programs (default: faust-rs, faustprobe, faust; without faust, its part is skipped).
"""
import os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
DSP, LIB, PREFIX = os.path.join(ROOT, 'dsp'), 'pipeorgan.lib', 'po'
FAUSTRS, FAUSTPROBE, FAUST = (os.environ.get(k, d) for k, d in (('FAUSTRS', 'faust-rs'), ('FAUSTPROBE', 'faustprobe'), ('FAUST', 'faust')))
LINES = open(os.path.join(DSP, LIB), encoding='utf-8').read().split('\n')
RESERVED = {'declare', 'import', 'process'}


def blocks():
    """The documentation blocks: names, lines of markdown."""
    out, i = [], 0
    while i < len(LINES):
        if re.match(r'//-+`\(%s\.\)' % PREFIX, LINES[i]):
            names, text = re.findall(r'`\(%s\.\)(\w+)`' % PREFIX, LINES[i]), []
            i += 1
            while not re.match(r'//-{20,}$', LINES[i]):
                assert LINES[i].startswith('//'), f'line {i + 1}: the block of {names[0]} is not closed'
                text.append(LINES[i][3:])
                i += 1
            out.append((names, text))
        i += 1
    return out


def section(text, title):
    """The code of a section of a block."""
    if f'#### {title}' not in text:
        return None
    a = text.index(f'#### {title}')
    b = text.index('```', a)
    return text[b + 1:text.index('```', b + 1)]


def definitions():
    """The public names defined at the top level (column 0, outside comments, with blocks and environments)."""
    names, depth = [], 0
    for line in LINES:
        code = re.sub(r'"[^"]*"', '""', line).split('//')[0]
        m = re.match(r'([A-Za-z]\w*)\s*(\([^=]*\))?\s*(=|$)', code) if depth == 0 else None
        if m and m[1] not in RESERVED and not re.search(r'library\(""\)', code) and m[1] not in names:
            names.append(m[1])
        elif m and re.search(r'library\(""\)', code) and len(m[1]) > 2:   # the instruments; a prefix has two letters
            names.append(m[1])
        depth += len(re.findall(r'[{(]', code)) - len(re.findall(r'[})]', code))
    return names


def arguments(call):
    """The arguments of `(a, b, (c, d))...`, a text that starts with its parenthesis."""
    args, depth, start = [], 0, 1
    for i, c in enumerate(call):
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                return args + [call[start:i].strip()]
        elif c == ',' and depth == 1:
            args.append(call[start:i].strip())
            start = i + 1


def run(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, errors='replace')


def compile_(text, path, both):
    """Compiles with faust-rs, and with faust when both; returns an error or None."""
    open(path, 'w', encoding='utf-8').write(text)
    for prog in [FAUSTRS] + ([FAUST] if both and shutil.which(FAUST) else []):
        r = run([prog, '-I', DSP, path, '-o', os.devnull])
        if r.returncode:
            return f'{prog}: {(r.stderr or r.stdout).strip()[:400]}'


def usage(name, line, test, both, tmp):
    """`in : call : out`: the call, with the arguments of its Test, has the inputs and the outputs shown."""
    parts = re.split(r'\s+:\s+', line.strip())
    k = next(i for i, p in enumerate(parts) if re.match(r'%s\b' % name, p))
    ins, call, outs = ' : '.join(parts[:k]), parts[k], ' : '.join(parts[k + 1:])
    env = '\n'.join(l for l in test if re.match(r'\w+ = library', l))
    tested = next((l for l in test if l.startswith(f'{name}_test')), '')
    body = '\n'.join(test)
    at = body.find(f'{PREFIX}.{name}', body.find(f'{name}_test'))
    if not tested or at < 0:
        return f'{name}: no {name}_test that calls {PREFIX}.{name}'
    if '(' in call:
        formal, actual = arguments(call[call.index('('):]), arguments(body[at + len(PREFIX) + 1 + len(name):])
        if len(formal) != len(actual):
            return f'{name}: {len(formal)} parameters in Usage, {len(actual)} in Test'
        for p, q in zip(formal, actual):       # `si.bus(n)`: the signals that depend on a parameter
            ins, outs = (re.sub(r'\b%s\b' % p, q, x) if re.match(r'\w+$', p + q) else x for x in (ins, outs))
        # a local name of the test (a feedback) is given 0
        call = f'{name}({", ".join(a if re.search(PREFIX + "[.]|st[.]|os[.]|ba[.]|^room$|^[-(0-9]", a) else "0" for a in actual)})'
    bus = lambda b: b or '0 : !'
    n_out = f'outputs({outs})' if outs else '0'
    n_in = f'inputs({ins})' if ins else '0'
    program = f'{env}\nsi = library("signals.lib");\nf = {PREFIX}.{call};\nok(1) = 1; process = ok((inputs(f) == {n_in}) & (outputs(f) == {n_out}));\n'
    e = compile_(program, os.path.join(tmp, f'{name}_usage.dsp'), both)
    return e and f'{name}: Usage `{line.strip()}`: {e}'


def test(name, code, both, tmp):
    path = os.path.join(tmp, f'{name}_test.dsp')
    e = compile_('\n'.join(code) + f'\nprocess = {name}_test;\n', path, both)
    if e:
        return f'{name}: Test: {e}'
    held = ['--at', '100', 'gate=1'] if name.endswith('_ui') and 'Pipe' in name else []
    r = run([FAUSTPROBE, '--double', '--in', 'zero', '--sr', '48000', '-n', '9600', '-I', DSP, '--format', 'csv', *held, path])
    if r.returncode:
        return f'{name}: Test: {r.stderr.strip()[:300]}'
    values = [float(v) for l in r.stdout.split('\n') for v in l.split(',')[1:] if re.match(r'[-+0-9.a-zA-Z]+$', v) and re.match(r'\d', l)]
    if not values or any(v != v or abs(v) == float('inf') for v in values):
        return f'{name}: Test: {len(values)} values, some are not finite'
    if max(map(abs, values)) < 1e-6:
        return f'{name}: Test: silent'


def coloured(lines):
    """A code block is Faust unless it says otherwise: GitHub only colours a block that names its language."""
    out, inside = [], False
    for l in lines:
        if l.startswith('```'):
            inside = not inside
            l = '```faust' if inside and l.strip() == '```' else l
        out.append(l)
    return out


def markdown(bl):
    """The page of the library, as doc/scripts/faustlib2md of faustlibraries makes it."""
    out, i, by = [f'<!-- Generated by scripts/check_lib.py --write from dsp/{LIB}. Do not edit. -->', f'# {LIB}', ''], 1, {n[0]: t for n, t in bl}
    while not LINES[i].startswith('//####'):
        out.append(LINES[i][3:])
        i += 1
    while i < len(LINES):
        l = LINES[i]
        m = re.match(r'//=+([^=]+?)=+$', l)
        if m:
            out += ['', f'## {m[1].strip()}', '']
            i += 1
            while not re.match(r'//=+$', LINES[i]):
                assert re.match(r'//( |$)', LINES[i]), f'line {i + 1}: the section {m[1].strip()} is not closed (a title that is not for the page: //*** title ***)'
                out.append(LINES[i][3:])
                i += 1
        m = re.match(r'//-+`\(%s\.\)(\w+)`' % PREFIX, l)
        if m:
            out += ['', '---', '', '### ' + re.sub(r'^-+|-+$', '', l[2:]), ''] + by[m[1]]
        i += 1
    return '\n'.join(coloured(out)) + '\n'


def tests_file(bl):
    libs, tests = [], []
    for names, text in bl:
        for l in section(text, 'Test'):
            (libs if re.match(r'\w+ = library', l) else tests).append(l)
    return f'// Generated by scripts/check_lib.py --write from the Test sections of dsp/{LIB}. Do not edit.\n// One program per test: faust-rs -I dsp -pn fluePipe_test tests/pipeorgan_tests.dsp\n' + '\n'.join(sorted(set(libs))) + '\n\n' + '\n'.join(tests) + '\n'


def main():
    bl, errors = blocks(), []
    documented = [n for names, _ in bl for n in names]
    errors += [f'{n}: no documentation block' for n in definitions() if n not in documented]
    errors += [f'{n}: documented but not defined' for n in documented if n not in definitions()]
    text = '\n'.join(LINES)
    errors += [f'{n}: no license GPL-3.0-only' for n in documented if not re.search(r'^declare %s license "GPL-3.0-only";' % n, text, re.M)]
    jobs, both_count = [], 0
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(6) as pool:
        for names, t in bl:
            u, c, both = section(t, 'Usage'), section(t, 'Test'), 'faust-rs only' not in ' '.join(t)
            both_count += both * len(names)
            if not u or not c or not t[0].strip():
                errors.append(f'{names[0]}: a description, a Usage and a Test are needed')
                continue
            for p in (arguments(u[0][u[0].index('('):]) if '(' in u[0] and not u[0].startswith('si.bus') and len(names) == 1 else []):
                if re.match(r'\w+$', p) and not re.search(r'^\* .*`%s`' % p, '\n'.join(t), re.M):
                    errors.append(f'{names[0]}: the parameter {p} is not described')
            if section(t, 'Example'):
                jobs.append(pool.submit(lambda n, x, b: (lambda e: e and f'{n}: Example: {e}')(compile_('\n'.join(x), os.path.join(tmp, f'{n}_example.dsp'), b)), names[0], section(t, 'Example'), both and not any('_ui' in l for l in section(t, 'Example'))))
            for n in names:
                line = next((l for l in u if re.search(r'\b%s\b' % n, l)), None)
                if line is None:
                    errors.append(f'{n}: not in its Usage')
                    continue
                if not re.search(r'\b%s\.' % n, line):     # not `violin.LOW`: an environment
                    jobs.append(pool.submit(usage, n, line, c, both, tmp))
                jobs.append(pool.submit(test, n, c, both, tmp))
        errors += [e for e in (j.result() for j in jobs) if e]
    for path, new in (('docs/pipeorgan.md', markdown(bl)), ('tests/pipeorgan_tests.dsp', tests_file(bl))):
        full = os.path.join(ROOT, path)
        if '--write' in sys.argv:
            os.makedirs(os.path.dirname(full), exist_ok=True)
            open(full, 'w', encoding='utf-8').write(new)
            print(f'wrote {path}')
        elif not os.path.exists(full) or open(full, encoding='utf-8').read() != new:
            errors.append(f'{path} is not up to date: make lib-doc')
    print('\n'.join(errors) or f'dsp/{LIB}: {len(documented)} public symbols documented, their Usage, Example and Test compile, their Test sounds, {both_count} of them with faust too')
    sys.exit(bool(errors))


main()
