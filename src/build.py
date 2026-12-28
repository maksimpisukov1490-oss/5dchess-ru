import re, struct, sys, os, subprocess, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from translations import TR

HERE = os.path.dirname(os.path.abspath(__file__))
BIN = os.environ.get('GAME_BIN', '/mnt/data/SteamLibrary/steamapps/common/5dchesswithmultiversetimetravel/5dchesswithmultiversetimetravel')
b = open(BIN, 'rb').read()
_dis_txt = subprocess.check_output(['objdump', '-d', '-C', '--no-show-raw-insn', BIN], text=True)
DIS = _dis_txt.splitlines()

# map lea rip-relative xrefs
pat=re.compile(r'^\s*([0-9a-f]+):\s+lea\s+0x[0-9a-f]+\(%rip\),%\w+\s+#\s*([0-9a-f]+)')
refs={}
for l in DIS:
    m=pat.match(l)
    if not m: continue
    ia=int(m.group(1),16); tgt=int(m.group(2),16)
    refs.setdefault(tgt,[]).append(ia)

# excluded xref sites: charset use of "The Present" at make_font_atlas_data call0
EXCLUDE_SITES={0xa05ab}
# make call sites of make_font_atlas_data
call_sites=[]
for l in DIS:
    m=re.match(r'^\s*([0-9a-f]+):\s+call\s+28ca0 <make_font_atlas_data', l)
    if m: call_sites.append(int(m.group(1),16))

# build strings blob, encoded cp1251
str_list=[]
str_offsets=[]
blob=bytearray()
addr_to_str={}
for addr,txt in TR.items():
    # verify source string at addr
    end=b.find(b'\0',addr)
    orig=b[addr:end]
    enc=txt.encode('cp1251')
    # validate encodable chars: ASCII printable or cp1251 cyrillic
    addr_to_str[addr]=len(str_list)
    str_offsets.append(len(blob))
    blob+=enc+b'\0'
    str_list.append((addr,orig,txt))

xref_patches=[]
for addr,idx in addr_to_str.items():
    for site in refs.get(addr,[]):
        if site in EXCLUDE_SITES:
            continue
        # verify instruction is lea (7 bytes) and disp at site+3
        raw=b[site:site+7]
        if not (raw[0] in (0x48,0x4c,0x49,0x4d) and raw[1]==0x8d):
            print('WARN non-lea at',hex(site),raw.hex(), 'for', hex(addr))
            continue
        xref_patches.append((site+3,idx))

# data pointer slots in loaded data region (file 0x115dc8..0x117bb8 -> vaddr file+0x1000)
data_patches=[]
for addr,idx in addr_to_str.items():
    pat8=struct.pack('<Q',addr)
    start=0x115dc8; end=0x117bb8
    pos=start
    while True:
        i=b.find(pat8,pos,end)
        if i<0: break
        data_patches.append((i+0x1000,idx))
        pos=i+1

# extra codepoint list: Russian letters + original 4 latin ext
cyr=[0x0401,0x0451]+list(range(0x0410,0x0450))
extra=cyr+[0x0101,0x0146,0x0161,0x017e]

with open(os.path.join(HERE,'ru_data.h'),'w') as f:
    f.write('#pragma once\n')
    f.write('#include <stdint.h>\n')
    f.write('struct ru_patch { uint32_t off; uint32_t str; };\n')
    f.write('static const unsigned char ru_blob[] = {\n')
    for i in range(0,len(blob),16):
        f.write('  '+','.join(str(x) for x in blob[i:i+16])+',\n')
    f.write(' 0\n};\n')
    f.write('static const uint32_t ru_str_off[] = {'+','.join(map(str,str_offsets))+'};\n')
    f.write('static const struct ru_patch ru_xref_patches[] = {'+','.join('{%d,%d}'%(o,s) for o,s in xref_patches)+'};\n')
    f.write('static const struct ru_patch ru_data_patches[] = {'+','.join('{%d,%d}'%(o,s) for o,s in data_patches)+'};\n')
    f.write('static const uint32_t ru_call_sites[] = {'+','.join(map(str,call_sites))+' };\n')
    f.write('static const uint32_t ru_extra_cp[] = {'+','.join(map(str,extra))+' };\n')
    f.write('static const int ru_extra_count = %d;\n' % len(extra))
    f.write('static const int ru_xref_count = %d;\n' % len(xref_patches))
    f.write('static const int ru_data_count = %d;\n' % len(data_patches))
    f.write('static const int ru_call_count = %d;\n' % len(call_sites))
    f.write('static const int ru_str_count = %d;\n' % len(str_list))
print('strings',len(str_list),'blob',len(blob),'xrefs',len(xref_patches),'data',len(data_patches),'calls',len(call_sites))
for addr,orig,txt in str_list:
    print(hex(addr),'refs', [hex(s) for s in refs.get(addr,[]) if s not in EXCLUDE_SITES], 'data', [hex(o) for o,i in data_patches if i==addr_to_str[addr]])
