#!/usr/bin/env python3
"""Pi4000: runs the Pi 500's USB driver in QEMU, presses keys and moves the mouse.
Called by scripts/test-pi500-usb-qemu.sh."""
import json, re, socket, subprocess, sys, tempfile, time, os

image, log = sys.argv[1:3]
tmp = tempfile.mkdtemp()
pat = lambda o, n, k: bytes((i * 7 + (i >> 9) * 13 + k) & 0xff for i in range(o, o + n))
open(tmp + '/stick', 'wb').write(pat(0, 4 << 20, 0))
q = subprocess.Popen(['qemu-system-aarch64', '-M', 'virt,highmem=off', '-cpu', 'cortex-a72', '-m', '256', '-smp', '3', '-accel', 'tcg,thread=single', '-display', 'none',
                      '-kernel', image, '-serial', f'file:{log}', '-qmp', f'unix:{tmp}/qmp,server=on,wait=off',
                      '-device', 'qemu-xhci,id=a', '-device', 'qemu-xhci,id=b',
                      '-device', 'usb-kbd,bus=a.0', '-device', 'usb-hub,id=h,bus=b.0,port=1', '-device', 'usb-mouse,bus=b.0,port=1.2',
                      '-blockdev', f'driver=file,node-name=st,filename={tmp}/stick,auto-read-only=off', '-device', 'usb-storage,id=stick,bus=b.0,port=2,drive=st'])
def text(): return open(log, errors='replace').read() if os.path.exists(log) else ''
def wait(pattern, seconds=20):
    end = time.time() + seconds
    while time.time() < end:
        if re.search(pattern, text()): return True
        time.sleep(.1)
    return False
bad = 0
def check(what, ok):
    global bad
    print('  ok    ' if ok else '  FAILED', what); bad += not ok
try:
    while not os.path.exists(f'{tmp}/qmp'): time.sleep(.1)
    s = socket.socket(socket.AF_UNIX); s.connect(f'{tmp}/qmp'); f = s.makefile('rw')
    f.readline()
    def qmp(cmd, **a):
        f.write(json.dumps({'execute': cmd, 'arguments': a}) + '\n'); f.flush()
        while True:
            r = json.loads(f.readline())
            if 'return' in r or 'error' in r: return r
    qmp('qmp_capabilities')
    key = lambda c, down: qmp('input-send-event', events=[{'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': c}}}])
    move = lambda x, y: qmp('input-send-event', events=[{'type': 'rel', 'data': {'axis': 'x', 'value': x}}, {'type': 'rel', 'data': {'axis': 'y', 'value': y}}])
    check('both controllers run', wait('SHOW') and text().count('running: USBSTS 0') == 2)
    check('keyboard and mouse found, the mouse behind a hub', wait(r'ready: 1 keyboard\(s\), 1 mouse'))
    key('a', True); time.sleep(.2); key('a', False); time.sleep(.2); move(7, -3)
    check('before the Amiga: keys and mouse shown as text', wait(r'key \(\d+\): 00 00 04') and wait(r'mouse \(\d+\): 00 07 fd'))
    check('Amiga part started', wait('RUN'))
    time.sleep(.5)
    for i in range(40): key('a', True); time.sleep(.04); key('a', False); time.sleep(.04); move(5, 2); time.sleep(.02)
    time.sleep(1)
    t = text().split('RUN')[-1]
    check('40 times the A key, pressed and released', t.count('RAW 20') == 40 and t.count('RAW a0') == 40)
    check('40 mouse movements', t.count('MOUSE 5 2 0') == 40)
    for i in range(3): key('caps_lock', True); time.sleep(.1); key('caps_lock', False); time.sleep(.2)
    key('b', True); time.sleep(.1); key('b', False); time.sleep(.3)
    check('Caps Lock: its light is set, the keyboard goes on', text().count('RAW 62') == 3 and 'RAW 35' in text() and 'refused' not in text() and text().count('took its Caps Lock light') == 1)
    qmp('device_add', driver='usb-mouse', bus='a.0', id='late')
    check('a mouse plugged in later, other controller', wait(r'RUN[\s\S]*mouse on slot', 10))
    time.sleep(.5); move(9, 9)
    check('... and it moves', wait('MOUSE 9 9 0', 5))
    check('a USB stick was there before the Amiga: 8192 sectors', wait('STICK 1 8192'))
    check('read, written, read back, put away, refused where it must be', wait(r'STICK DONE 0\b', 30))
    d = open(tmp + '/stick', 'rb').read()
    want = bytearray(pat(0, 4 << 20, 0))
    for n in range(1, 201, 33): want[(1000 + n) * 512:(1000 + 2 * n) * 512] = pat((1000 + n) * 512, n * 512, 99)
    check('the stick holds that and nothing else', d == bytes(want))
    time.sleep(.5); qmp('device_del', id='stick')
    check('pulled in the middle of reading: an error, no hang', wait('STICK GONE after many', 25))
    time.sleep(3); qmp('device_add', driver='usb-storage', bus='b.0', port='2', id='stick2', drive='st')
    check('back: read again; what was meant for before is refused', wait('STICK BACK old -1 new 0', 25))
finally:
    q.kill(); q.wait()
print('FAILED' if bad else 'PASSED')
sys.exit(bad != 0)
