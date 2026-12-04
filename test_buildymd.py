#!/usr/bin/env python3
"""test_buildymd.py - buildymd.py: the line, written once, rewritten on a new day."""
import os
import tempfile

import buildymd

fails = 0


def check(ok, what):
    global fails
    if not ok:
        fails += 1
        print('FAILED:', what)


check(buildymd.text('261204') == '#define BUILD_YMD L"261204"\n', 'the define')
with tempfile.TemporaryDirectory() as d:
    p = os.path.join(d, 'buildymd.h')
    check(buildymd.write(p, '261204'), 'a new file: written')
    check(open(p, 'rb').read() == b'#define BUILD_YMD L"261204"\n', 'its bytes (LF, ascii)')
    check(not buildymd.write(p, '261204'), 'the same day: left alone')
    check(buildymd.write(p, '261205'), 'the next day: written')
    check(open(p).read() == buildymd.text('261205'), 'the next day: its date')
print('test_buildymd: %d failed' % fails)
raise SystemExit(fails)
