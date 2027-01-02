#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
d=$(mktemp -d)
trap 'rm -f "$d"/{host,native.so,m1disk.wasm,m1flip.wasm}; rmdir "$d"' EXIT
python3 examples.py "$d"
node - "$d" <<'JS'
const fs=require('node:fs');
for(const [file,fn] of [['disk',x=>x&1],['flip',x=>(x&3)^3]]) {
 const wasm=fs.readFileSync(process.argv[2]+'/m1'+file+'.wasm');
 const {tick}=new WebAssembly.Instance(new WebAssembly.Module(wasm)).exports;
 for(let i=0;i<65536;i++) if(tick(i)!==fn(i)) throw Error(file);
}
JS
cc -O2 -shared -fPIC native.c -o "$d/native.so"
wc -c "$d/native.so"
for flags in '-O2' '-O1 -fsanitize=address,undefined -fno-sanitize-recover=all'; do
    cc $flags -Wall -Wextra -Werror host.c vm.c -ldl -o "$d/host"
    "$d/host" "$d/native.so" "$d/m1disk.wasm" "$d/m1flip.wasm"
done
