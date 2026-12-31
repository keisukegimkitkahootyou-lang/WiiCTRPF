import struct

LINK_A, LINK_B = 0x80800000, 0x80810000

loader = open('loader.bin', 'rb').read()
a = open('main_a.bin', 'rb').read()
b = open('main_b.bin', 'rb').read()
assert len(loader) <= 0x1800, f'loader too big: {len(loader)}'
assert len(a) == len(b), 'main size mismatch'
a += bytes(-len(a) % 4)
b += bytes(-len(b) % 4)

# 2つの番地でリンクした差から、書き直す場所の一覧を作る
rel = []
for i in range(0, len(a), 4):
    x, y = struct.unpack('>I', a[i:i+4])[0], struct.unpack('>I', b[i:i+4])[0]
    if x == y:
        continue
    if x >> 26 == 18 and y >> 26 == 18 and ((x - y) & 0x03FFFFFC) == LINK_B - LINK_A:
        rel.append(i | 1 << 30)
        continue
    for off in (0, 2):
        h, k = struct.unpack('>H', a[i+off:i+off+2])[0], struct.unpack('>H', b[i+off:i+off+2])[0]
        if h != k:
            assert (k - h) & 0xFFFF == 1, f'cannot relocate at {i:#x}: {x:08X} {y:08X}'
            rel.append(i + off)

main = a + struct.pack(f'>{len(rel) + 1}I', *rel, len(rel))

jump = 0x48000000 | ((0x80001800 - 0x800095DC) & 0x03FFFFFC)
xml = f'''<wiidisc version="1">
  <id game="RMC"><region type="J"/></id>
  <options><section name="MKW Mod"><option name="Mod Menu" default="1">
    <choice name="Enabled"><patch id="modmenu"/></choice>
  </option></section></options>
  <patch id="modmenu" root="/mkwmod">
    <file disc="/mkwmod_main.bin" external="main.bin" create="true"/>
    <memory offset="0x80001800" valuefile="code.bin"/>
    <memory offset="0x800095DC" value="{jump:08X}" original="81830000"/>
  </patch>
</wiidisc>
'''
import os
os.makedirs('out/riivolution', exist_ok=True)
os.makedirs('out/mkwmod', exist_ok=True)
open('out/riivolution/mkwmod.xml', 'w').write(xml)
open('out/mkwmod/code.bin', 'wb').write(loader)
open('out/mkwmod/main.bin', 'wb').write(main)
print('loader', len(loader), 'main', len(main), 'relocs', len(rel))
