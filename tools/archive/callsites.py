import json, sys, collections, re
from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB
import os
A = os.path.expanduser('~/ativ_lib/decrypted/PCSA00068/analysis/eboot.data.json')
d = json.load(open(A))
names = set(sys.argv[2:])
f = d['functions']                    # name -> stub address
addr2name = {a: n for n, a in f.items() if n in names}
blocks = d['blocks']
def byte_at(addr, n):
    for b in blocks:
        if b['start'] <= addr < b['start'] + b['size']:
            o = addr - b['start']
            return bytes.fromhex(b['bytes'][o*2:(o+n)*2])
    return b''
md = Cs(CS_ARCH_ARM, CS_MODE_THUMB); md.detail = False
calls = collections.defaultdict(list)
for lo, hi, ent in d['bodies']:
    code = byte_at(lo, hi - lo)
    ins = list(md.disasm(code, lo))
    for i, x in enumerate(ins):
        if x.mnemonic in ('bl', 'blx'):
            m = re.match(r'#?(0x[0-9a-f]+)$', x.op_str)
            if m and int(m.group(1), 16) in addr2name:
                nm = addr2name[int(m.group(1), 16)]
                arg = None
                for y in reversed(ins[max(0, i-8):i]):          # last write to r0 in the 8 instructions before
                    if y.op_str.startswith('r0,') and y.mnemonic in ('movs', 'mov', 'mov.w', 'movw'):
                        mm = re.match(r'r0, #(0x[0-9a-f]+|\d+)$', y.op_str)
                        arg = int(mm.group(1), 0) if mm else 'reg'
                        break
                    if y.op_str.startswith('r0,'): arg = 'other'; break
                calls[nm].append((x.address, arg))
out = {n: {'stub': hex(f[n]) if n in f else None, 'callsites': len(calls.get(n, [])), 'r0_args': [hex(a) if isinstance(a, int) else a for _, a in calls.get(n, [])][:40]} for n in sorted(names)}
json.dump(out, open(os.path.expanduser('~/callsites.json'), 'w'), indent=1)
for n, v in out.items(): print(f"{n:34} stub {v['stub']}  callsites {v['callsites']:>3}  r0 {v['r0_args'][:8]}")
