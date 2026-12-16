#!/usr/bin/env python3
"""Unpack a MediaTek Android boot image: extract kernel, ramdisk and any
appended device-tree blobs (DTB). MTK packs kernel+DTB together as the
'kernel' blob; the DTB(s) carry the 0xd00dfeed FDT magic."""
import struct, sys, os, re

def parse(path):
    data = open(path, 'rb').read()
    if data[:8] != b'ANDROID!':
        sys.exit(f"no ANDROID! magic in {path}")
    kernel_size  = struct.unpack('<I', data[8:12])[0]
    ramdisk_size = struct.unpack('<I', data[16:20])[0]
    page_size    = struct.unpack('<I', data[36:40])[0]
    hdr_ver      = struct.unpack('<I', data[40:44])[0]
    os_ver       = struct.unpack('<I', data[44:48])[0]
    name         = data[48:64].rstrip(b'\0').decode('latin1')
    cmdline      = data[64:64+512].split(b'\0', 1)[0].decode('latin1')
    print(f"kernel_size={kernel_size} ramdisk_size={ramdisk_size} "
          f"page_size={page_size} hdr_ver={hdr_ver} os_ver={hex(os_ver)}")
    print(f"name={name!r}")
    print(f"cmdline={cmdline!r}")
    # v0 layout: header (1 page) | kernel | ramdisk | second | dtb...
    off = page_size
    kernel = data[off:off+kernel_size]
    off += (kernel_size + page_size - 1) // page_size * page_size
    ramdisk = data[off:off+ramdisk_size]
    off += (ramdisk_size + page_size - 1) // page_size * page_size
    tail = data[off:]
    return data, kernel, ramdisk, tail, page_size

def find_dtbs(blob, base=0):
    out = []
    for m in re.finditer(b'\xd0\x0d\xfe\xed', blob):
        a = m.start()
        if a + 8 > len(blob):
            continue
        totalsize = struct.unpack('>I', blob[a+4:a+8])[0]
        if 40 <= totalsize <= len(blob) - a:
            out.append((base + a, totalsize))
    return out

if __name__ == '__main__':
    path = sys.argv[1]
    outdir = sys.argv[2] if len(sys.argv) > 2 else '.'
    os.makedirs(outdir, exist_ok=True)
    data, kernel, ramdisk, tail, page = parse(path)
    open(os.path.join(outdir, 'kernel.bin'), 'wb').write(kernel)
    open(os.path.join(outdir, 'ramdisk.gz'), 'wb').write(ramdisk)
    open(os.path.join(outdir, 'tail.bin'), 'wb').write(tail)
    print(f"kernel blob: {len(kernel)} bytes -> kernel.bin")
    print(f"ramdisk:     {len(ramdisk)} bytes -> ramdisk.gz")
    print(f"tail:        {len(tail)} bytes -> tail.bin")
    print(f"kernel blob head: {kernel[:16].hex()}  ({kernel[:4]})")
    # DTBs: search kernel blob, ramdisk, and tail
    found = []
    for blob, base, label in ((kernel, page, 'kernel'), (ramdisk, 0, 'ramdisk'), (tail, 0, 'tail')):
        for off, size in find_dtbs(blob, base):
            found.append((off, size, label))
    if not found:
        print("no DTB magic found")
        sys.exit(1)
    for i, (off, size, label) in enumerate(found):
        print(f"DTB #{i}: abs offset {off} size {size} (in {label})")
        fn = os.path.join(outdir, f'board-{i}.dtb')
        open(fn, 'wb').write(data[off:off+size])
        print(f"  wrote {fn}")
