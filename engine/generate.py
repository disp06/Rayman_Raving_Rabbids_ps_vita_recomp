"""Generate bounded 32-bit x86 integer routines for the supported Steam PE."""
import collections
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

SHA = "409eaf7588a12c8ce96c69060b6f0c036a924e4e202efc8ee00425fd065550e9"
BASE, START, END = 0x400000, 0x401000, 0x7fb7f5
REG = ("eax","ecx","edx","ebx","esp","ebp","esi","edi")

def leaf(data, va):
    """Fuse flag producers with adjacent supported conditional branches."""
    p = va - BASE
    lines = []
    def take(n, signed=False):
        nonlocal p
        if p+n > END-BASE:
            raise ValueError("outside text")
        v = int.from_bytes(data[p:p+n],"little",signed=signed)
        p += n
        return v
    def imm(n, signed=False):
        return "0x%xu" % (take(n,signed)&0xffffffff)
    def reg(i):
        return "g->r[%d]" % i
    labels, jumps, deps = {},set(),set()
    def condition(expr,right="0u"):
        op=take(1)
        if op==15:
            op=take(1)-16
            delta=take(4,True)
        else:
            delta=take(1,True)
        if op not in (0x72,0x73,0x74,0x75,0x76,0x77,0x7c,0x7d,0x7e,0x7f): raise ValueError("unsupported condition")
        target=p+delta
        if target<va-BASE: raise ValueError("external branch")
        jumps.add(target)
        rel={2:"<",3:">=",4:"==",5:"!=",6:"<=",7:">",12:"<",13:">=",14:"<=",15:">"}[op&15]
        bias="0x80000000u" if op>=124 else "0u"
        lines.append(f"if((({expr})^{bias}){rel}(({right})^{bias}))goto L{target:x};")
    for _ in range(64):
        labels[p]=len(lines)
        op = take(1)
        if op==0xe8:
            rel=take(4,True)
            target=BASE+p+rel
            deps.add(target)
            lines.append("if(!nested(g,0x%x,0x%x))return;"%(target,BASE+p))
            continue
        if op in (0xc3,0xc2):
            pop = take(2) if op==0xc2 else 0
            if not lines:
                raise ValueError("empty return")
            lines.extend(["g->ip=rd(g,g->r[4],4);", "g->r[4]+=%du;" % (4+pop)])
            lines.append("return;")
            if jumps and max(jumps)>=p: continue
            if jumps-labels.keys(): raise ValueError("unaligned branch")
            for target in sorted(jumps,reverse=True):
                lines.insert(labels[target],"L%x: if(g->fault || !g->fuel){g->fault=1;return;}g->fuel--;"%target)
            return lines,p+BASE,deps,len(jumps)
        if op in (0xa1,0xa3):
            addr=imm(4)
            lines.append("g->r[0]=rd(g,%s,4);"%addr if op==0xa1 else "wr(g,%s,g->r[0]);"%addr)
            continue
        if op in (0x68,0x6a) or 0x50<=op<=0x57:
            value=reg(op&7) if op<=0x57 else imm(1 if op==0x6a else 4,True)
            lines.extend(["wr(g,g->r[4]-4u,%s);"%value,"g->r[4]-=4u;"])
            continue
        if 0x58<=op<=0x5f and op!=0x5c:
            lines.extend([reg(op&7)+"=rd(g,g->r[4],4);","g->r[4]+=4u;"])
            continue
        if 0xb8<=op<=0xbf:
            lines.append(reg(op-0xb8)+"="+imm(4)+";")
            continue
        if 0x40<=op<=0x4f:
            lines.append(reg(op&7)+("++;" if op<0x48 else "--;"))
            continue
        if op in (5,0x25,0x2d,0x35,0xd):
            lines.append(reg(0)+{5:"+",37:"&",45:"-",53:"^",13:"|"}[op]+"="+imm(4)+";")
            continue
        if op==15:
            op=0xf00+take(1)
        if op not in (0x85,0x84,0x39,0x3b,0x8a,0x8b,0x89,0x8d,0xc7,0x83,0x81,0xc1,0x33,0x31,0x03,0x2b,0x23,0x0b,0xfb6,0xfb7):
            raise ValueError("opcode %x"%op)
        modrm=take(1)
        m,r,b=modrm>>6,(modrm>>3)&7,modrm&7
        dst=reg(r)
        if m==3:
            if op in (0x8d,0xfb6,0xfb7):
                raise ValueError("unsupported register form")
            src=reg(b)
        else:
            if b==4 and take(1)!=0x24:
                raise ValueError("indexed addressing")
            addr=imm(4) if not m and b==5 else reg(b)
            if m:
                addr+="+"+imm(1 if m==1 else 4,True)
            src="rd(g,%s,%d)"%(addr,{0xfb6:1,0xfb7:2}.get(op,4))
        if op in (0x85,0x39,0x3b):
            if op==0x85: condition(dst+"&"+src)
            elif op==0x39: condition(src,dst)
            else: condition(dst,src)
        elif op==0x84 and m==3 and b<4 and r<4:
            condition("((%s&%s&255u)<<24)"%(dst,src))
        elif op==0x8a and m!=3 and r<4:
            lines.append("%s=(%s&0xffffff00u)|rd(g,%s,1);"%(dst,dst,addr))
        elif op in (0x84,0x8a):raise ValueError("byte form")
        elif op in (0x83,0x81) and r==7:
            condition(src,imm(1 if op==0x83 else 4,True))
        elif op in (0x89,0xc7):
            if op==0xc7 and r:
                raise ValueError("invalid store")
            value=dst if op==0x89 else imm(4)
            lines.append(("wr(g,%s,%s);"%(addr,value)) if m!=3 else src+"="+value+";")
        elif op==0x8d:
            lines.append(dst+"="+addr+";")
        elif op in (0x81,0x83,0xc1,0x31):
            if m!=3:
                raise ValueError("memory ALU")
            if op==0x31:
                lines.append(src+"^="+dst+";")
            elif op==0xc1 and r in (4,5):
                lines.append(src+("<<=" if r==4 else ">>=")+str(take(1)&31)+";")
            elif op!=0xc1 and r in (0,1,4,5,6):
                lines.append(src+{0:"+",1:"|",4:"&",5:"-",6:"^"}[r]+"="+imm(4 if op==0x81 else 1,True)+";")
            else:
                raise ValueError("unsupported ALU")
        else:
            lines.append(dst+{0x33:"^",3:"+",43:"-",35:"&",11:"|"}.get(op,"")+"="+src+";")
    raise ValueError("instruction limit")

def main(exe,out):
    data=Path(exe).read_bytes()
    if hashlib.sha256(data).hexdigest()!=SHA:
        sys.exit("Unsupported Steam executable")
    out=Path(out)
    out.mkdir(exist_ok=True,parents=True)
    calls=collections.Counter()
    direct=indirect=outside=0
    with subprocess.Popen(["objdump","-d","-j",".text","-Mintel","--no-show-raw-insn",
                           str(Path(exe).resolve())],stdout=subprocess.PIPE,text=True) as proc:
        for line in proc.stdout:
            if "call" not in line: continue
            match=re.match(r"^\s*([0-9a-f]+):\s+call\s+(\S+)",line)
            if not match: continue
            at=int(match[1],16)
            if not match[2].startswith("0x") or data[at-BASE]!=232:
                indirect+=1
                continue
            target=int(match[2],16)
            if START<=target<END:
                direct+=1
                calls[target]+=1
            else:
                outside+=1
    if proc.returncode or not calls: sys.exit("Cannot disassemble .text")
    reject=collections.Counter()
    rows=[]
    with (out/"guest.inc").open("w") as f:
        ready={}
        for va in sorted(calls):
            try: lines,end,deps,branches=leaf(data,va)
            except ValueError as exc:
                reject[str(exc)]+=1
                continue
            ready[va]=(lines,end,deps,branches)
        while True:
            missing=[v for v,x in ready.items() if x[2]-ready.keys()]
            if not missing: break
            for v in missing: del ready[v]
            reject["untranslated callee"]+=len(missing)
        for va,(lines,end,deps,branches) in ready.items():
            rows.append((va,end,calls[va]))
            print("static void g%x(Guest *g){"%va,*lines,"}",sep="\n",file=f)
        print("static const Target targets[]={",file=f)
        for va,_,_ in rows: print("{0x%x,g%x},"%(va,va),file=f)
        print("};",file=f)
    report=dict(branching=sum(bool(x[3]) for x in ready.values()),calling=sum(bool(x[2]) for x in ready.values()),sha256=SHA,direct_sites=direct,indirect_sites=indirect,
        outside_text=outside,candidates=len(calls),emitted=len(rows),
        sites_to_emitted=sum(x[2] for x in rows),rejected=dict(reject.most_common()))
    print(json.dumps(report,indent=2))
    (out/"coverage.json").write_text(json.dumps(report,indent=2)+"\n")
    (out/"targets.tsv").write_text("address\tend_exclusive\tcall_sites\n"+"".join(
        "%08x\t%08x\t%d\n"%row for row in rows))
if __name__=="__main__":
    main(*sys.argv[1:])
