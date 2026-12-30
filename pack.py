import os
code = open('code.bin','rb').read()
assert len(code) <= 0x1800, 'コードが大きすぎます'
jump = 0x48000000 | ((0x80001800 - 0x800095DC) & 0x03FFFFFC)
xml = f'''<wiidisc version="1">
  <id game="RMC"><region type="J"/></id>
  <options><section name="MKW Mod"><option name="Mod Menu" default="1">
    <choice name="Enabled"><patch id="modmenu"/></choice>
  </option></section></options>
  <patch id="modmenu" root="/mkwmod">
    <memory offset="0x80001800" valuefile="code.bin"/>
    <memory offset="0x800095DC" value="{jump:08X}" original="81830000"/>
  </patch>
</wiidisc>
'''
os.makedirs('out/riivolution', exist_ok=True)
os.makedirs('out/mkwmod', exist_ok=True)
open('out/riivolution/mkwmod.xml','w').write(xml)
open('out/mkwmod/code.bin','wb').write(code)
print(len(code), 'bytes')
