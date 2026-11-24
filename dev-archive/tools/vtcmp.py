# Compare our UVRGameEngine vtable (UGVR.dll, RVA from the linker map) slot by slot with Engine.dll's UGameEngine one.
import sys, struct, pefile
eng = pefile.PE(sys.argv[1]); ours = pefile.PE(sys.argv[2]); our_vt = int(sys.argv[3], 16); n = int(sys.argv[4])
eb = eng.OPTIONAL_HEADER.ImageBase; ob = ours.OPTIONAL_HEADER.ImageBase
enames = {s.address: s.name.decode() for s in eng.DIRECTORY_ENTRY_EXPORT.symbols if s.name}
vt = next(a for a, nm in enames.items() if nm.startswith('??_7UGameEngine@@6BUObject'))
def iat_of(pe, base):
    t = {}
    for d in pe.DIRECTORY_ENTRY_IMPORT:
        for i in d.imports:
            t[i.address - base] = (i.name or b'?').decode()
    return t
iat = iat_of(ours, ob); eiat = iat_of(eng, eb)
img = ours.get_memory_mapped_image(); eimg = eng.get_memory_mapped_image()
def thunk(im, table, rva):
    b = im[rva:rva+6]
    if b[:2] == b'\xff\x25':
        tgt = rva + 6 + struct.unpack('<i', b[2:6])[0]
        return table.get(tgt, 'IAT?%x' % tgt)
    if b[:1] == b'\xe9':
        r2 = rva + 5 + struct.unpack('<i', b[1:5])[0]
        return enames.get(r2) if im is eimg else None
    return None
bad = 0
for k in range(n):
    e = struct.unpack('<Q', eimg[vt+8*k:vt+8*k+8])[0] - eb
    o = struct.unpack('<Q', img[our_vt+8*k:our_vt+8*k+8])[0] - ob
    en = enames.get(e) or thunk(eimg, eiat, e) or '?%x' % e
    on = thunk(img, iat, o) or 'OURS@%x' % o
    same = en == on
    if not same: bad += 1
    print('%3d %s  engine=%s\n      ours=%s' % (k, 'ok ' if same else 'DIFF', en[:100], on[:100]))
print('diffs', bad)
