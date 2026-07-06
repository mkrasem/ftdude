#!/usr/bin/env python3
# mock_ftdude.py - simulates an ATmega328P behind the ftdude CLI so the
# hardware test suite can run without any hardware:
#   python3 hw_test.py --ftdude ./mock_ftdude.py --yes
# Chip state persists in /tmp/mock_chip_state.json (delete to reset).
import sys, os, json
STATE="/tmp/mock_chip_state.json"; CHIP=[0x1E,0x95,0x0F]
PART_SIG={"m328p":[0x1E,0x95,0x0F],"m8":[0x1E,0x93,0x07]}
FSZ=32768; ESZ=1024; FUSE_BITS={"EESAVE":(1,3)}
def load():
    if os.path.exists(STATE): return json.load(open(STATE))
    return {"flash":"FF"*FSZ,"eeprom":"FF"*ESZ,"fuses":[0xFF,0xDE,0xFD]}
def save(s): json.dump(s,open(STATE,"w"))
def fmt1(f,v): return {"d":str(v),"b":"0b"+format(v,'08b'),"o":"0%o"%v}.get(f,"0x%02X"%v)
def read_ihex(p):
    img=bytearray(b'\xFF'*max(FSZ,ESZ)); n=0
    for ln in open(p):
        ln=ln.strip()
        if not ln.startswith(":"): continue
        b=bytes.fromhex(ln[1:]); c=b[0]; a=(b[1]<<8)|b[2]; t=b[3]
        if t==0:
            img[a:a+c]=b[4:4+c]; n=max(n,a+c)
        elif t==1: break
    return img,n
def write_ihex(p,data):
    with open(p,"w") as f:
        for a in range(0,len(data),16):
            r=data[a:a+16]; s=len(r)+((a>>8)&0xFF)+(a&0xFF)+sum(r)
            f.write(":%02X%04X00%s%02X\r\n"%(len(r),a,"".join("%02X"%x for x in r),(-s)&0xFF))
        f.write(":00000001FF\r\n")
def die(m,c=2): sys.stderr.write("ftdude: "+m+"\n"); sys.exit(c)

av=sys.argv[1:]
quiet="-q" in av; dry="-n" in av; noerase="-D" in av; force="-F" in av
part=None; ops=[]; fset=[]; do_fuses="--fuses" in av; do_id="--id" in av; do_fset="--fuses-set" in av
i=0
CONV={"--flash":("flash","w","i"),"--dump":("flash","r","i"),"--verify":("flash","v","i"),
      "--flash-bin":("flash","w","r"),"--dump-bin":("flash","r","r"),
      "--eeprom":("eeprom","w","i"),"--eeprom-dump":("eeprom","r","i"),"--eeprom-verify":("eeprom","v","i")}
while i<len(av):
    x=av[i]
    if x=="-p": part=av[i+1]; i+=2; continue
    if x=="-U":
        p=av[i+1].split(":"); ops.append((p[0],p[1],p[2] if len(p)>2 else "",p[3] if len(p)>3 else "i")); i+=2; continue
    if x in CONV: m,o,fm=CONV[x]; ops.append((m,o,av[i+1],fm)); i+=2; continue
    if x=="--fuses-set":
        j=i+1
        while j<len(av) and not av[j].startswith("-"): fset.append(av[j]); j+=1
        i=j; continue
    i+=1
if not quiet: sys.stderr.write("ftdude v1.1.0-mock\n")
if part=="?":
    print("m328p m328pb m168p m88p m8 m2560 m32 t85 t2313"); sys.exit(0)
st=load(); flash=bytearray.fromhex(st["flash"]); ee=bytearray.fromhex(st["eeprom"]); fuses=list(st["fuses"])
def sigcheck():
    if part in PART_SIG and PART_SIG[part]!=CHIP and not force:
        die("signature mismatch (%s = %s, read %s) -- use -F"%(part," ".join("%02X"%x for x in PART_SIG[part])," ".join("%02X"%x for x in CHIP)))
def loadbin(fil,sz): d=open(fil,'rb').read(); img=bytearray(b'\xFF'*sz); img[:len(d)]=d; return img,len(d)

for (mem,op,fil,fmt) in ops:
    if mem=="signature" and op=="r": print(" ".join(fmt1(fmt,x) for x in CHIP)); continue
    if mem in ("lfuse","hfuse","efuse") and op=="r": print(fmt1(fmt,fuses[{"lfuse":0,"hfuse":1,"efuse":2}[mem]])); continue
    if mem=="flash":
        sigcheck()
        if op=="w":
            if dry: sys.stderr.write("[dry-run] would write flash\n"); continue
            if noerase: sys.stderr.write("Skipping chip erase (-D)\n")
            img,n=(loadbin(fil,FSZ) if fmt=='r' else read_ihex(fil)); flash[:]=img[:FSZ]; st["flash"]=flash.hex().upper(); save(st)
            if not quiet: sys.stderr.write("OK: %d bytes verified\n"%n)
        elif op=="r":
            (open(fil,'wb').write(bytes(flash)) if fmt=='r' else write_ihex(fil,flash))
            if not quiet: sys.stderr.write("Wrote %s\n"%fil)
        elif op=="v":
            img,n=(loadbin(fil,FSZ) if fmt=='r' else read_ihex(fil))
            if all(flash[k]==img[k] for k in range(n)):
                if not quiet: sys.stderr.write("OK: %d bytes verified\n"%n)
            else: die("flash verify mismatch",1)
    if mem=="eeprom":
        sigcheck()
        if op=="w":
            if dry: sys.stderr.write("[dry-run] would write eeprom\n"); continue
            img,n=read_ihex(fil); changed=sum(1 for k in range(n) if ee[k]!=img[k])
            for k in range(n): ee[k]=img[k]
            st["eeprom"]=ee.hex().upper(); save(st)
            if not quiet: sys.stderr.write("  %d changed, %d unchanged (skipped)\n"%(changed,n-changed)); sys.stderr.write("OK: %d EEPROM bytes verified\n"%n)
        elif op=="r": write_ihex(fil,ee); sys.stderr.write("Wrote %s\n"%fil)
        elif op=="v":
            img,n=read_ihex(fil)
            if all(ee[k]==img[k] for k in range(n)):
                if not quiet: sys.stderr.write("OK verified\n")
            else: die("eeprom verify mismatch",1)

if do_fset and fset:
    sigcheck()
    if dry:
        sys.stderr.write("[dry-run] would write fuses\n")
    else:
        for a in fset:
            nm,_,v=a.partition("="); v=int(v)
            if nm.upper() in FUSE_BITS:
                by,bit=FUSE_BITS[nm.upper()]
                if v: fuses[by]|=(1<<bit)
                else: fuses[by]&=~(1<<bit)
        st["fuses"]=fuses; save(st)
        if not quiet: sys.stderr.write("OK: fuses updated and verified.\n")
    sys.exit(0)
if do_fuses:
    if not quiet: sys.stderr.write("lfuse=0x%02X hfuse=0x%02X efuse=0x%02X (decoded...)\n"%tuple(fuses))
    sys.exit(0)
if do_id:
    if not quiet: sys.stderr.write("Signature: %s -> m328p\n"%" ".join("%02X"%x for x in CHIP)); sys.exit(0)
sys.exit(0)
