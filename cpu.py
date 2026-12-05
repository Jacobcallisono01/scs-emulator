"""Instruction-level W65C02 interpreter, shared opcode table for SDK assembler."""
# op/address-mode/base cycles. Page-cross additions handled in interpreter.
ROWS=[
'BRK/i/7 ORA/ix/6 NOP/m/2 NOP/i/1 TSB/z/5 ORA/z/3 ASL/z/5 RMB0/z/5 PHP/i/3 ORA/m/2 ASL/A/2 NOP/i/1 TSB/a/6 ORA/a/4 ASL/a/6 BBR0/zr/5',
'BPL/r/2 ORA/iy/5 ORA/zi/5 NOP/i/1 TRB/z/5 ORA/zx/4 ASL/zx/6 RMB1/z/5 CLC/i/2 ORA/ay/4 INC/A/2 NOP/i/1 TRB/a/6 ORA/ax/4 ASL/ax/6 BBR1/zr/5',
'JSR/a/6 AND/ix/6 NOP/m/2 NOP/i/1 BIT/z/3 AND/z/3 ROL/z/5 RMB2/z/5 PLP/i/4 AND/m/2 ROL/A/2 NOP/i/1 BIT/a/4 AND/a/4 ROL/a/6 BBR2/zr/5',
'BMI/r/2 AND/iy/5 AND/zi/5 NOP/i/1 BIT/zx/4 AND/zx/4 ROL/zx/6 RMB3/z/5 SEC/i/2 AND/ay/4 DEC/A/2 NOP/i/1 BIT/ax/4 AND/ax/4 ROL/ax/6 BBR3/zr/5',
'RTI/i/6 EOR/ix/6 NOP/m/2 NOP/i/1 NOP/z/3 EOR/z/3 LSR/z/5 RMB4/z/5 PHA/i/3 EOR/m/2 LSR/A/2 NOP/i/1 JMP/a/3 EOR/a/4 LSR/a/6 BBR4/zr/5',
'BVC/r/2 EOR/iy/5 EOR/zi/5 NOP/i/1 NOP/zx/4 EOR/zx/4 LSR/zx/6 RMB5/z/5 CLI/i/2 EOR/ay/4 PHY/i/3 NOP/i/1 NOP/a/8 EOR/ax/4 LSR/ax/6 BBR5/zr/5',
'RTS/i/6 ADC/ix/6 NOP/m/2 NOP/i/1 STZ/z/3 ADC/z/3 ROR/z/5 RMB6/z/5 PLA/i/4 ADC/m/2 ROR/A/2 NOP/i/1 JMP/ind/6 ADC/a/4 ROR/a/6 BBR6/zr/5',
'BVS/r/2 ADC/iy/5 ADC/zi/5 NOP/i/1 STZ/zx/4 ADC/zx/4 ROR/zx/6 RMB7/z/5 SEI/i/2 ADC/ay/4 PLY/i/4 NOP/i/1 JMP/aix/6 ADC/ax/4 ROR/ax/6 BBR7/zr/5',
'BRA/r/2 STA/ix/6 NOP/m/2 NOP/i/1 STY/z/3 STA/z/3 STX/z/3 SMB0/z/5 DEY/i/2 BIT/m/2 TXA/i/2 NOP/i/1 STY/a/4 STA/a/4 STX/a/4 BBS0/zr/5',
'BCC/r/2 STA/iy/6 STA/zi/5 NOP/i/1 STY/zx/4 STA/zx/4 STX/zy/4 SMB1/z/5 TYA/i/2 STA/ay/5 TXS/i/2 NOP/i/1 STZ/a/4 STA/ax/5 STZ/ax/5 BBS1/zr/5',
'LDY/m/2 LDA/ix/6 LDX/m/2 NOP/i/1 LDY/z/3 LDA/z/3 LDX/z/3 SMB2/z/5 TAY/i/2 LDA/m/2 TAX/i/2 NOP/i/1 LDY/a/4 LDA/a/4 LDX/a/4 BBS2/zr/5',
'BCS/r/2 LDA/iy/5 LDA/zi/5 NOP/i/1 LDY/zx/4 LDA/zx/4 LDX/zy/4 SMB3/z/5 CLV/i/2 LDA/ay/4 TSX/i/2 NOP/i/1 LDY/ax/4 LDA/ax/4 LDX/ay/4 BBS3/zr/5',
'CPY/m/2 CMP/ix/6 NOP/m/2 NOP/i/1 CPY/z/3 CMP/z/3 DEC/z/5 SMB4/z/5 INY/i/2 CMP/m/2 DEX/i/2 WAI/i/3 CPY/a/4 CMP/a/4 DEC/a/6 BBS4/zr/5',
'BNE/r/2 CMP/iy/5 CMP/zi/5 NOP/i/1 NOP/zx/4 CMP/zx/4 DEC/zx/6 SMB5/z/5 CLD/i/2 CMP/ay/4 PHX/i/3 STP/i/3 NOP/a/4 CMP/ax/4 DEC/ax/7 BBS5/zr/5',
'CPX/m/2 SBC/ix/6 NOP/m/2 NOP/i/1 CPX/z/3 SBC/z/3 INC/z/5 SMB6/z/5 INX/i/2 SBC/m/2 NOP/i/2 NOP/i/1 CPX/a/4 SBC/a/4 INC/a/6 BBS6/zr/5',
'BEQ/r/2 SBC/iy/5 SBC/zi/5 NOP/i/1 NOP/zx/4 SBC/zx/4 INC/zx/6 SMB7/z/5 SED/i/2 SBC/ay/4 PLX/i/4 NOP/i/1 NOP/a/4 SBC/ax/4 INC/ax/7 BBS7/zr/5']
OPS=[(n,m,int(t)) for row in ROWS for n,m,t in (x.split('/') for x in row.split())]
assert len(OPS)==256
C,Z,I,D,B,U,V,N=1,2,4,8,16,32,64,128
class CPU:
 def __init__(self,bus): self.bus=bus; self.reset()
 def reset(self):
  self.a=self.x=self.y=0;self.s=0xfd;self.p=I|U;self.pc=self.word(0xfffc);self.cycles=0;self.stop=self.wait=False
 def rd(self,a):return self.bus.read(a&65535)
 def wr(self,a,v):self.bus.write(a&65535,v&255)
 def word(self,a,zp=False):return self.rd(a)|(self.rd((a+1)&(255 if zp else 65535))<<8)
 def f(self):v=self.rd(self.pc);self.pc=(self.pc+1)&65535;return v
 def fw(self):return self.f()|(self.f()<<8)
 def flag(self,k,b):self.p=(self.p&~k)|(k if b else 0)
 def nz(self,v):v&=255;self.flag(Z,not v);self.flag(N,v&128);return v
 def push(self,v):self.wr(256+self.s,v);self.s=(self.s-1)&255
 def pop(self):self.s=(self.s+1)&255;return self.rd(256+self.s)
 def pushw(self,v):self.push(v>>8);self.push(v)
 def popw(self):return self.pop()|(self.pop()<<8)
 def interrupt(self,vec,brk=False):self.pushw(self.pc);self.push((self.p&~B)|U|(B if brk else 0));self.p=(self.p|I)&~D;self.pc=self.word(vec);self.wait=False
 def branch(self,v,yes):
  if not yes:return 0
  old=self.pc;self.pc=(old+(v if v<128 else v-256))&65535;return 1+int((old^self.pc)&0xff00!=0)
 def adc(self,v,sub):
  a=self.a;c=int(bool(self.p&C));r=a-v-(1-c) if sub else a+v+c
  self.flag(V,((a^v) if sub else ~(a^v))&(a^r)&128);self.flag(C,r>=0 if sub else r>255)
  if self.p&D:
   if sub:
    lo=(a&15)-(v&15)-(1-c);hi=(a>>4)-(v>>4)
    if lo<0:lo-=6;hi-=1
    if hi<0:hi-=6
    r=(hi<<4)|(lo&15)
   else:
    lo=(a&15)+(v&15)+c
    if lo>9:lo+=6
    hi=(a>>4)+(v>>4)+(lo>15)
    if hi>9:hi+=6
    self.flag(C,hi>15);r=(hi<<4)|(lo&15)
  self.a=self.nz(r)
 def step(self):
  if self.stop:t=1
  elif self.bus.nmi or (self.bus.irq and not self.p&I):
   vec=0xfffa if self.bus.nmi else 0xfffe;self.bus.nmi=False;self.interrupt(vec);t=7
  elif self.wait:
   if self.bus.irq:self.wait=False
   t=1
  else:t=self.execute()
  self.cycles+=t;self.bus.tick(t);return t
 def execute(self):
  op,mode,t=OPS[self.f()];a=0;v=0;cross=False
  if mode=='m':v=self.f()
  elif mode=='r':v=self.f()
  elif mode=='zr':a=self.f();v=self.f()
  elif mode=='z':a=self.f()
  elif mode=='zx':a=(self.f()+self.x)&255
  elif mode=='zy':a=(self.f()+self.y)&255
  elif mode=='a':a=self.fw()
  elif mode in ('ax','ay','iy'):
   base=self.word(self.f(),True) if mode=='iy' else self.fw();a=(base+(self.x if mode=='ax' else self.y))&65535;cross=bool((base^a)&0xff00)
  elif mode=='ix':a=self.word((self.f()+self.x)&255,True)
  elif mode=='zi':a=self.word(self.f(),True)
  elif mode=='ind':a=self.word(self.fw())
  elif mode=='aix':a=self.word(self.fw()+self.x)
  if op in ('LDA','LDX','LDY','ADC','SBC','AND','ORA','EOR','CMP','CPX','CPY','BIT','ASL','LSR','ROL','ROR','INC','DEC','TSB','TRB') or op.startswith(('RMB','SMB')):
   if mode=='A':v=self.a
   elif mode!='m':v=self.rd(a)
  if op in ('LDA','LDX','LDY'):setattr(self,op[-1].lower(),self.nz(v))
  elif op in ('STA','STX','STY','STZ'):self.wr(a,0 if op=='STZ' else getattr(self,op[-1].lower()))
  elif op in ('ADC','SBC'):self.adc(v,op=='SBC');t+=bool(self.p&D)
  elif op in ('AND','ORA','EOR'):self.a=self.nz(self.a&v if op=='AND' else self.a|v if op=='ORA' else self.a^v)
  elif op in ('CMP','CPX','CPY'):
   r=getattr(self,'a' if op=='CMP' else op[-1].lower());self.flag(C,r>=v);self.nz(r-v)
  elif op=='BIT':
   self.flag(Z,not self.a&v)
   if mode!='m':self.flag(N,v&128);self.flag(V,v&64)
  elif op in ('TSB','TRB'):self.flag(Z,not self.a&v);self.wr(a,v|self.a if op=='TSB' else v&~self.a)
  elif op in ('ASL','LSR','ROL','ROR','INC','DEC'):
   c=int(bool(self.p&C))
   if op in ('ASL','ROL'):self.flag(C,v&128);v=(v<<1)|(c if op=='ROL' else 0)
   elif op in ('LSR','ROR'):self.flag(C,v&1);v=(v>>1)|((c<<7) if op=='ROR' else 0)
   else:v+=1 if op=='INC' else -1
   v=self.nz(v)
   if mode=='A':self.a=v
   else:self.wr(a,v)
  elif op.startswith(('RMB','SMB')):mask=1<<int(op[-1]);self.wr(a,v|mask if op.startswith('SMB') else v&~mask)
  elif op.startswith(('BBR','BBS')):t+=self.branch(v,bool(self.rd(a)&(1<<int(op[-1])))==op.startswith('BBS'))
  elif mode=='r':
   yes={'BRA':True,'BPL':not self.p&N,'BMI':self.p&N,'BVC':not self.p&V,'BVS':self.p&V,'BCC':not self.p&C,'BCS':self.p&C,'BNE':not self.p&Z,'BEQ':self.p&Z}[op];t+=self.branch(v,yes)
  elif op=='BRK':self.pc=(self.pc+1)&65535;self.interrupt(0xfffe,True)
  elif op=='JSR':self.pushw((self.pc-1)&65535);self.pc=a
  elif op=='JMP':self.pc=a
  elif op=='RTS':self.pc=(self.popw()+1)&65535
  elif op=='RTI':self.p=(self.pop()&~B)|U;self.pc=self.popw()
  elif op in ('PHA','PHX','PHY','PHP'):self.push(self.p|B|U if op=='PHP' else getattr(self,op[-1].lower()))
  elif op in ('PLA','PLX','PLY','PLP'):
   v=self.pop()
   if op=='PLP':self.p=(v&~B)|U
   else:setattr(self,op[-1].lower(),self.nz(v))
  elif op in ('CLC','SEC','CLI','SEI','CLD','SED','CLV'):self.flag({'C':C,'I':I,'D':D,'V':V}[op[-1]],op[0]=='S')
  elif op in ('INX','INY','DEX','DEY'):r=op[-1].lower();setattr(self,r,self.nz(getattr(self,r)+(1 if op[0]=='I' else -1)))
  elif op in ('TAX','TAY','TXA','TYA','TSX','TXS'):
   src,dst=op[1:].lower();v=getattr(self,src);setattr(self,dst,v if dst=='s' else self.nz(v))
  elif op=='WAI':self.wait=True
  elif op=='STP':self.stop=True
  if cross and mode in ('ax','ay','iy') and op in ('LDA','LDX','LDY','ADC','SBC','AND','ORA','EOR','CMP','BIT','ASL','LSR','ROL','ROR'):t+=1
  return t
