#!/usr/bin/env python3
"""SCS assembler, cartridge packer and inspector."""
import argparse,ast,re,sys
from pathlib import Path
from cpu import OPS
from scsformat import *
ENC={(n,m):i for i,(n,m,t) in enumerate(OPS) if n!='NOP'};ENC['NOP','i']=0xea
LENGTH={'i':1,'A':1,'m':2,'z':2,'zx':2,'zy':2,'ix':2,'iy':2,'zi':2,'r':2,'zr':3,'a':3,'ax':3,'ay':3,'ind':3,'aix':3}
def expr(s,names):
 s=s.strip();prefix=s[:1]
 if prefix in ('<','>') and not s.startswith(('<<','>>')):
  v=expr(s[1:],names);return (v if prefix=='<' else v>>8)&255
 s=re.sub(r'\$([0-9a-fA-F]+)',r'0x\1',s);s=re.sub(r'(?<![\w)])%([01]+)',r'0b\1',s)
 def e(n):
  if isinstance(n,ast.Constant) and isinstance(n.value,int):return n.value
  if isinstance(n,ast.Constant) and isinstance(n.value,str) and len(n.value)==1:return ord(n.value)
  if isinstance(n,ast.Name):return names[n.id.upper()]
  if isinstance(n,ast.UnaryOp):
   v=e(n.operand);return -v if isinstance(n.op,ast.USub) else ~v if isinstance(n.op,ast.Invert) else v if isinstance(n.op,ast.UAdd) else bad()
  if isinstance(n,ast.BinOp):
   a,b=e(n.left),e(n.right);f={ast.Add:lambda:a+b,ast.Sub:lambda:a-b,ast.Mult:lambda:a*b,ast.FloorDiv:lambda:a//b,ast.Mod:lambda:a%b,ast.LShift:lambda:a<<b,ast.RShift:lambda:a>>b,ast.BitOr:lambda:a|b,ast.BitAnd:lambda:a&b,ast.BitXor:lambda:a^b};return f[type(n.op)]()
  return bad()
 def bad():raise ValueError('invalid expression '+s)
 return e(ast.parse(s,mode='eval').body)
def split(s):return [x.strip() for x in re.split(r',(?=(?:[^"\']|"[^"]*"|\'[^\']*\')*$)',s)]
def source(path,depth=0):
 if depth>16:raise ValueError('include nesting too deep')
 for i,line in enumerate(path.read_text().splitlines(),1):
  line=re.split(r';(?=(?:[^"\']|"[^"]*"|\'[^\']*\')*$)',line)[0].strip()
  if not line:continue
  if line.lower().startswith('.include '):yield from source(path.parent/ast.literal_eval(line[9:].strip()),depth+1)
  else:yield path,i,line

def operand(op,s,names):
 if not s:return ('A' if (op,'A') in ENC else 'i'),[]
 if s.upper()=='A' and (op,'A') in ENC:return 'A',[]
 if (op,'r') in ENC:return 'r',[s]
 if (op,'zr') in ENC:return 'zr',split(s)
 if s.startswith('#'):return 'm',[s[1:]]
 m=re.fullmatch(r'\((.+),\s*[xX]\)',s)
 if m:return ('aix' if op=='JMP' else 'ix'),[m[1]]
 m=re.fullmatch(r'\((.+)\),\s*[yY]',s)
 if m:return 'iy',[m[1]]
 if s.startswith('(') and s.endswith(')'):return ('ind' if op=='JMP' else 'zi'),[s[1:-1]]
 m=re.fullmatch(r'(.+),\s*([xXyY])',s);q=m[1].strip() if m else s;idx=m[2].lower() if m else '';force=q.startswith('!');q=q[1:] if force else q
 try:small=0<=expr(q,names)<256
 except KeyError:small=False
 z='z'+idx;a='a'+idx
 return (z if not force and (op,z) in ENC and (small or (op,a) not in ENC) else a),[q]
def assemble(path, rom_size=None, mapped=False):
 names={};records=[];pc=0xc000
 for file,line,s in source(Path(path)):
  try:
   match=re.match(r'([A-Za-z_][\w]*):',s)
   if match:
    name=match[1].upper()
    if name in names:raise ValueError('duplicate label '+name)
    names[name]=pc;s=s[match.end():].strip()
    if not s:continue
   match=re.fullmatch(r'([A-Za-z_][\w]*)\s*=\s*(.+)',s)
   if match:names[match[1].upper()]=expr(match[2],names);continue
   parts=s.split(None,1);op=parts[0].upper();arg=parts[1] if len(parts)>1 else ''
   if op=='.ORG':pc=expr(arg,names);continue
   if op in ('.BYTE','.WORD','.TEXT','.FILL','.INCBIN'):
    args=split(arg)
    if op=='.TEXT':data=ast.literal_eval(arg).encode('cp437');size=len(data);args=[data]
    elif op=='.INCBIN':data=(file.parent/ast.literal_eval(arg)).read_bytes();size=len(data);args=[data]
    elif op=='.FILL':size=expr(args[0],names)
    else:size=len(args)*(2 if op=='.WORD' else 1)
    records.append((file,line,pc,op,args));pc+=size;continue
   mode,args=operand(op,arg,names)
   if (op,mode) not in ENC:raise ValueError(f'unsupported addressing mode {op} {arg} ({mode})')
   records.append((file,line,pc,(op,mode),args));pc+=LENGTH[mode]
  except Exception as ex:raise ValueError(f'{file}:{line}: {ex}') from ex
 data=bytearray([255])*49152;used=set();low=65536
 for file,line,pc,op,args in records:
  try:
   def val(x,bits=8):
    v=expr(x,names)
    if not -(1<<(bits-1))<=v<(1<<bits):raise ValueError(f'value out of {bits}-bit range: {x}')
    return v&((1<<bits)-1)
   if isinstance(op,str):
    if op in ('.TEXT','.INCBIN'):b=args[0]
    elif op=='.BYTE':b=bytes(val(x) for x in args)
    elif op=='.WORD':b=b''.join(val(x,16).to_bytes(2,'little') for x in args)
    else:b=bytes([val(args[1]) if len(args)>1 else 0])*expr(args[0],names)
   else:
    n,m=op;b=bytes([ENC[op]])
    if m in ('r','zr'):
     off=expr(args[-1],names)-(pc+LENGTH[m]);
     if not -128<=off<=127:raise ValueError('branch target out of range')
     b+=(bytes([val(args[0])]) if m=='zr' else b'')+bytes([off&255])
    elif LENGTH[m]>1:b+=val(args[0],8*(LENGTH[m]-1)).to_bytes(LENGTH[m]-1,'little')
   if pc<0x4000 or pc+len(b)>65536:raise ValueError('assembly outside cartridge ROM $4000–$FFFF')
   if any(a in used for a in range(pc,pc+len(b))):raise ValueError('overlapping output')
   used.update(range(pc,pc+len(b)));data[pc-0x4000:pc-0x4000+len(b)]=b;low=min(low,pc)
  except Exception as ex:raise ValueError(f'{file}:{line}: {ex}') from ex
 if not {0xfffc,0xfffd}<=used:raise ValueError('reset vector $FFFC is missing')
 sizes=(16,32,48) if mapped else (2,4,8,16,32,48)
 if rom_size is None:rom_size=next(k for k in sizes if 65536-k*1024<=low)
 start=65536-rom_size*1024
 if start>low:raise ValueError(f"program begins at ${low:04X}, outside requested {rom_size} KiB ROM (${start:04X}–$FFFF)")
 return bytes(data[start-0x4000:])
def main():
 p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest='cmd',required=True)
 for c in ('asm','pack'):
  q=sub.add_parser(c);q.add_argument('input');q.add_argument('-o','--output',required=True);q.add_argument('--mapper',choices=NAMES,default='NONE');q.add_argument('--chr',action='append',default=[],help='CHR ROM image (repeat to concatenate images in order)');q.add_argument('--vram',type=int,choices=SIZES,default=8);q.add_argument('--maxia',action='store_true')
 sub.choices['asm'].add_argument('--rom-size',type=int,choices=(2,4,8,16,32,48),help='PRG size in KiB; defaults to smallest fitting image')
 q=sub.add_parser('info');q.add_argument('input')
 a=p.parse_args()
 try:
  if a.cmd=='info':m,v,f,p,c=unpack(Path(a.input).read_bytes());print(f'{NAMES[m]} | PRG {len(p)} bytes | CHR {len(c)} bytes | minimum VRAM {v} KiB | Maxia {bool(f&1)}');return
  prg=assemble(a.input,a.rom_size,a.mapper!='NONE') if a.cmd=='asm' else Path(a.input).read_bytes();ch=b''.join(Path(x).read_bytes() for x in a.chr)
  Path(a.output).write_bytes(pack(prg,ch,NAMES.index(a.mapper),a.vram,int(a.maxia)));print(f'Wrote {a.output}: {len(prg)} PRG + {len(ch)} CHR bytes')
 except (ValueError,OSError,SyntaxError,KeyError) as e:p.exit(1,f'error: {e}\n')
if __name__=='__main__':main()
