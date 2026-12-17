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

# Specialize the byte-load loop at VA 0x428580 for terminated archive names.
# mov eax,arg; lea edx,[eax+1]; mov cl,[eax]; inc eax; test cl,cl;
# jne back; sub eax,edx; ret. Keep native pointers on 64-bit test hosts.
loop = bytes.fromhex("8b442404 8d5001 8a08 40 84c9 75f9 2bc2 c3")
if data[0x28580:0x28580+len(loop)] != loop:
    sys.exit("Unexpected name length loop")
print("""__attribute__((noinline)) static uint32_t fn_428580(const char *eax) {
    const char *edx = eax + 1;
    char cl;
    do { cl = *eax++; } while (cl);
    return (uint32_t)(eax - edx);
}""")

# Specialize the two little-endian loads in the Jade block loop. Preserve
# register operations, with EBX advancement handled by the caller.
for offset in (0x3cb894, 0x3cb8bb):
    block = bytes.fromhex("0fb633 33c9 8a6b01 8d4301 33d2 8a7002 83c304 0bf1 40 8a10 c1e210")
    if data[offset:offset+len(block)] != block:
        sys.exit("Unexpected block header code")
    merge = data[offset+len(block):offset+len(block)+2]
    if merge not in (b'\x0b\xd6', b'\x0b\xf2'):
        sys.exit("Unexpected block size merge")
    print(f"static inline uint32_t load_{offset+0x400000:x}(const unsigned char *ebx) {{")
    print("""    uint32_t esi = ebx[0], ecx = (uint32_t)ebx[1] << 8;
    const unsigned char *eax = ebx + 1;
    uint32_t edx = (uint32_t)eax[2] << 8;
    esi |= ecx;
    eax++;
    edx |= *eax;
    edx <<= 16;""")
    print("    return " + ("edx | esi" if merge[1] == 214 else "esi | edx") + ";\n}")
