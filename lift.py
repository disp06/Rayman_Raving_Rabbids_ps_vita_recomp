"""Translate supported unary leaf functions in one Steam build to unsigned C."""
import hashlib
from pathlib import Path
import sys

data = Path(sys.argv[1]).read_bytes()
if hashlib.sha256(data).hexdigest() != '409eaf7588a12c8ce96c69060b6f0c036a924e4e202efc8ee00425fd065550e9':
    sys.exit("Unsupported Jade_enr.exe build")
# Prefix, C operation, immediate length, signed immediate
ops = [('83c0', '+', 1, True), ('05', '+', 4, False),
       ('25', '&', 4, False), ('83e0', '&', 1, True), ('c1e8', '>>', 1, False)]
for off in (0x52c0,0x258a0,0x25a20,0x3a8010,0x3a8020,0x3ba6d0,0x3ba6e0,0x3ba6f0):
    if data[off:off+4] != bytes.fromhex('8b442404'):
        sys.exit('Expected mov eax,[esp+4]')
    p = off+4
    print(f'__attribute__((noinline)) static uint32_t fn_{0x400000+off:x}(uint32_t eax) {{')
    while data[p] != 0xc3:
        for code, op, size, signed in ops:
            prefix = bytes.fromhex(code)
            if data.startswith(prefix,p):
                p += len(prefix)
                imm = int.from_bytes(data[p:p+size],'little',signed=signed)
                p += size
                print(f'    eax {op}= {imm & (31 if op == ">>" else 0xffffffff)}u;')
                break
        else:
            sys.exit(f'Unsupported instruction at {p:x}')
    print('    return eax;\n}')
