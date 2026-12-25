#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Offline tests with a made-up tuning. Needs gcc, numpy and scipy, plays no sound."""
import ctypes as C, json, os, subprocess, sys, tempfile
import numpy as np
from scipy import signal

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
def shelf(f, gain, high=False):   # RBJ shelf, slope 1
    A, w = 10 ** (gain / 40), 2 * np.pi * f / 48000; c = np.cos(w) * (-1 if high else 1); s = np.sin(w) / 2 * 2 ** .5 * 2 * A ** .5
    b = [A * (A + 1 - (A - 1) * c + s), 2 * A * (A - 1 - (A + 1) * c), A * (A + 1 - (A - 1) * c - s)]
    a = [A + 1 + (A - 1) * c + s, -2 * (A - 1 + (A + 1) * c), A + 1 + (A - 1) * c - s]
    if high: b[1], a[1] = -b[1], -a[1]
    return [float(x / a[0]) for x in b + a[1:]]
EQ = [shelf(3000, -4, True), shelf(200, 2)]; VT = [-3.0 * i for i in range(1, 10)]
LS, HS = [shelf(150, i) for i in range(10)], [shelf(6000, i / 2, True) for i in range(10)]
def tuning():
    p = lambda n, v: {'type': 'primitive', 'name': n, 'value': v}; two = lambda t: [x for q in t for _ in (0, 1) for x in q]
    blk = lambda n, **k: {'type': 'complex', 'name': n, 'children': [p('Enabled', [True])] + [p(a, b) for a, b in k.items()]}
    t = dict(AttackTimeMs=[1.0] * 3, HoldTimeMs=[50.0] * 3, ReleaseTimeMs=[20.0] * 3)
    return {'metadata': {'name': 'synthetic'}, 'entities': [{'children': [{'name': 'R/EFX', 'children': [
        blk('MainEQ', Coefficients=two(EQ)), blk('VolumeDepLS', ValueTable=VT, Coefficients=two(LS)), blk('VolumeDepHS', ValueTable=VT, Coefficients=two(HS)),
        blk('VolumeDepMBDRC', ValueTable=VT, CrossoverFreqs=[300.0, 3000.0], ThresholdDb=[-6.0] * 30, Ratio=[2.0] * 30, PreGainDb=[0.0] * 30, **t),
        blk('Crystal', F0=[500.0], Bandwidth=[200.0], Limit=[-10.0], AttackTimeMs=[1.0], HoldTimeMs=[50.0], ReleaseTimeMs=[50.0])]}]}]}

F, H = C.POINTER(C.c_float), C.c_void_p
class Desc(C.Structure): _fields_ = [('id', C.c_ulong), ('label', C.c_char_p), ('pr', C.c_int), ('a', H), ('b', H), ('c', H), ('n', C.c_ulong), ('pd', H), ('pn', H), ('ph', H), ('im', H),
    ('inst', C.CFUNCTYPE(H, H, C.c_ulong)), ('conn', C.CFUNCTYPE(None, H, C.c_ulong, F)), ('act', C.CFUNCTYPE(None, H)), ('run', C.CFUNCTYPE(None, H, C.c_ulong)), ('ra', H), ('rg', H), ('de', H), ('cl', C.CFUNCTYPE(None, H))]
db = lambda x: 20 * np.log10(np.maximum(np.abs(x), 1e-12))
def ok(name, cond): print(('ok    ' if cond else 'FAILED ') + name); return bool(cond)

with tempfile.TemporaryDirectory() as T:
    ex = [sys.executable, R + '/tools/extract_tuning.py']; j, r = T + '/SurfaceAPO_0000.json', []
    json.dump(tuning(), open(j, 'w')); subprocess.run(ex + [j, T + '/tuning.h'], check=True)
    subprocess.run(['gcc', '-O2', '-Wall', '-Wextra', '-Wno-misleading-indentation', '-Werror', '-shared', '-fPIC', '-I' + T, '-o', T + '/s.so', R + '/src/surface_tuning.c', '-lm'], check=True)
    lib = C.CDLL(T + '/s.so'); lib.ladspa_descriptor.restype = C.POINTER(Desc); lib.ladspa_descriptor.argtypes = [C.c_ulong]; d = lib.ladspa_descriptor(0).contents
    def run(x, slider=1., bypass=0., boost=0., bs=1024):
        x = np.ascontiguousarray(x, np.float32); y = np.zeros_like(x); h = d.inst(None, 48000); d.act(h); k = [C.c_float(v) for v in (slider ** 3, slider ** 3, bypass, boost)]
        for i, v in enumerate(k): d.conn(h, 4 + i, C.pointer(v))
        for i in range(0, x.shape[1], bs):
            for c in (0, 1): d.conn(h, c, x[c, i:].ctypes.data_as(F)); d.conn(h, 2 + c, y[c, i:].ctypes.data_as(F))
            d.run(h, min(bs, x.shape[1] - i))
        d.cl(h); return y
    x = np.zeros((2, 48000)); x[:, 100] = 1e-3
    for n in (0, 3, 9):   # quiet signal: response must be exactly EQ + shelves of that volume step
        g = 10 ** (-3 * n / 20); y = run(x, g ** (1 / 1.75)); f = np.array([50, 200, 1000, 5000, 12000])
        got = [db(np.sum(y[0] * np.exp(-2j * np.pi * q * np.arange(48000) / 48000)) / 1e-3 / g) for q in f]
        want = [sum(db(signal.freqz(q[:3], [1] + q[3:], [2 * np.pi * v / 48000])[1][0]) for q in EQ + [LS[n], HS[n]]) for v in f]
        r.append(ok(f'frequency response at {-3 * n} dB', np.allclose(got, want, atol=.1)))
    w = np.random.default_rng(1).standard_normal((2, 96000)) * .4; sq = np.sign(np.sin(np.arange(96000) * 2 * np.pi * 90 / 48000)) * np.ones((2, 1))
    r += [ok('never clips', max(np.abs(run(w, boost=9.)).max(), np.abs(run(sq, boost=6.)).max()) < .9999),
          ok('mute is silent', np.abs(run(w, 0.)).max() == 0), ok('invalid samples are caught', np.isfinite(run(np.full((2, 4800), np.nan))).all()),
          ok('independent of block size', np.array_equal(run(w, .6, bs=64), run(w, .6))), ok('bypass is transparent', np.allclose(run(w / 4, bypass=1.)[:, 960:], w[:, :-960] / 4, atol=1e-6)),
          ok('rejects other sample rates', not d.inst(None, 44100))]
    def refused(change):
        t = tuning(); change({c['name']: {p['name']: p for p in c['children']} for c in t['entities'][0]['children'][0]['children']}); json.dump(t, open(j, 'w'))
        return subprocess.run(ex + [j, T + '/x.h'], capture_output=True).returncode != 0
    r += [ok('refuses unstable filters', refused(lambda b: b['MainEQ']['Coefficients']['value'].__setitem__(4, 1.2))),
          ok('refuses broken tables', refused(lambda b: b['VolumeDepMBDRC']['Ratio']['value'].pop())),
          ok('refuses absurd gain', refused(lambda b: b['VolumeDepMBDRC']['PreGainDb']['value'].__setitem__(0, 60.0)))]
sys.exit(not all(r))
