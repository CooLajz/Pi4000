# v2.08: a 52 MB copy in pieces of 64 KB (the size not told before, as the Finder
# does), deleted again; then a copy that stands still and is broken off.
import os, sys, time, smbclient
H=r"\\10.77.0.2\amiga\adf"
smbclient.register_session("10.77.0.2", username="user", password="amiga")
t=time.time()
with smbclient.open_file(H+r"\gm.bin", mode="wb", buffering=0) as f:
    for i in range(832): f.write(bytes([i&255])*65536)
print("copy  %.1f s" % (time.time()-t))
t=time.time(); smbclient.remove(H+r"\gm.bin"); d=time.time()-t
print("delete %.2f s" % d, "OK" if d < 2 else "TOO SLOW")
f=smbclient.open_file(H+r"\still.bin", mode="wb", buffering=0)
for i in range(8): f.write(b"s"*65536)
time.sleep(7)
os._exit(0)
