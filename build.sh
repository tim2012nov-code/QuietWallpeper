#!/bin/sh
# MinGW-w64 + zlib + Python 3. mpv: положить mpv.exe и vulkan-1.dll в ./mpv/
# (mpv-v0.42.0-x86_64-pc-windows-msvc.zip из релизов github.com/mpv-player/mpv)
set -e
P=x86_64-w64-mingw32
F="-O2 -s -static -mwindows -lgdiplus -lole32 -lshell32 -lcomdlg32 -ladvapi32 -lgdi32 -luuid -ldwmapi -ld3d11 -ldxgi -lwinhttp -lbcrypt"
$P-windres r.rc r.o
$P-windres u.rc u.o
$P-g++ ui.cpp r.o -o QuietWall.exe $F
$P-g++ setup.cpp u.o -o uninstall.exe $F -lz
python3 - <<'PY'
import zlib,struct
files={10:'QuietWall.exe',11:'mpv/mpv.exe',12:'mpv/vulkan-1.dll',13:'uninstall.exe',14:'autocrop.lua'}
for i,p in files.items():
    d=open(p,'rb').read();open(f'p{i}.bin','wb').write(struct.pack('<I',len(d))+zlib.compress(d,9))
open('s.rc','w').write(open('u.rc').read()+''.join(f'{i} RCDATA "p{i}.bin"\n' for i in files))
PY
$P-windres s.rc s.o
$P-g++ setup.cpp s.o -o QuietWallSetup.exe $F -lz
