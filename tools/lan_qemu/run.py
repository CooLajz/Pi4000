#!/usr/bin/env python3
"""Pi4000: the network socket of the Pi 4 (machine/arm/bm_lan.c) in QEMU -
called by scripts/test-lan-qemu.sh. SPDX-License-Identifier: MIT

usage: run.py KERNEL ELF INITRAMFS DTB CARD OUT"""
import os, subprocess, sys, tempfile, time, urllib.request
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
import pi500_qemu as pq

kernel, elf, initramfs, dtb, card, out = sys.argv[1:]
WEB = 'http://127.0.0.1:18080'
popen = subprocess.Popen
pq.subprocess.Popen = lambda args, **k: popen(args + [
    '-netdev', 'user,id=lan,net=192.168.76.0/24,hostfwd=tcp:127.0.0.1:18080-:80', '-net', 'nic,netdev=lan'], **k)
bad = 0


def ok(what, good):
    global bad
    bad += not good
    print(('ok      ' if good else 'FAILED  ') + what, flush=True)


def page(path='/', data=None, wait=60):
    """the file page; None = no answer"""
    try:
        return urllib.request.urlopen(urllib.request.Request(WEB + path, data=data, method='PUT' if data else 'GET'), timeout=wait).read()
    except OSError:
        return None


def until(seconds, good):
    end = time.time() + seconds
    while time.time() < end:
        if good():
            return True
        time.sleep(2)
    return False


with tempfile.TemporaryDirectory() as tmp:
    q = pq.Qemu(tmp, kernel, initramfs, dtb, card)
    pq.subprocess.Popen = popen
    try:
        ok('an address by DHCP, the file page answers', until(200, lambda: page(wait=5) is not None))
        blob = os.urandom(2000000)
        ok('2 MB to the card', page('/api/up?path=adf/lan.adf', blob, 120) is not None)
        ok('and back, the same', page('/api/get?path=adf/lan.adf', wait=120) == blob)
        q.cmd('set_link lan off')
        time.sleep(8)
        q.cmd('set_link lan on')
        ok('cable pulled for 8 s and put back: the page is there again', until(60, lambda: page(wait=5) is not None))
        ok('the file is still right', page('/api/get?path=adf/lan.adf', wait=120) == blob)
        q.cmd('stop')
        m = q.memory(0, 0x80000000)
        open(out + '/lan-qemu-log.txt', 'w').write(pq.kernel_log(m, elf))
        ok('the log names the chip and the speed', m.find(b'socket chip 600d84a2 at 1, address') > 0 and m.find(b'cable: 1000 Mbit/s') > 0)
    finally:
        q.p.kill()
print('PASSED' if not bad else 'FAILED')
sys.exit(bool(bad))
