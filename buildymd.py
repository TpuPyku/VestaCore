#!/usr/bin/env python3
"""buildymd.py OUT.h - the build's date for an app's version (x.y.YYMMDD, like VestaHome's and the archives' names):
writes  #define BUILD_YMD L"YYMMDD"  into OUT.h, only when it changed (no rebuild for nothing). Called by build.bat.
"""
import os
import sys
import time


def text(ymd):
    return '#define BUILD_YMD L"%s"\n' % ymd


def write(path, ymd):
    want = text(ymd)
    if os.path.exists(path) and open(path, encoding='ascii').read() == want:
        return False
    with open(path, 'w', encoding='ascii', newline='') as f:
        f.write(want)
    return True


if __name__ == '__main__':
    if len(sys.argv) != 2:
        sys.exit('usage: buildymd.py OUT.h')
    write(sys.argv[1], time.strftime('%y%m%d'))
