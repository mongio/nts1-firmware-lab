"""Native boot parser and flash writer on virtual MCU. Physical flash registers are mocked; no actual device writes."""
import struct
from pathlib import Path
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_READ
from unicorn.arm_const import *
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);stock=Path('../main-120.vsb').read_bytes()[256:];candidate=Path('M120-Preset-OFFLINE-CANDIDATE.vsb').read_bytes()[256:]
import sys
initial=stock
if '--from-r4' in sys.argv:
 import base64, json, re, hashlib
 temp=bytearray(Path('../main-120.vsb').read_bytes())
 d=json.loads(re.search('MANIFEST=({.*?});',Path('base-r4.html').read_text())[1])
 for off,code in d['patches']:
  patch=base64.b64decode(code);temp[off:off+len(patch)]=patch
 assert hashlib.sha256(temp).hexdigest()==d['targetSha']
 initial=bytes(temp[256:])
 print('R4 -> R5 -> stock')
u.mem_map(0x08000000,0x80000);u.mem_write(0x08000000,initial);u.mem_map(0x20000000,0x20000);u.mem_map(0xc0000000,0x80000);u.mem_map(0x40023000,0x1000)
stop=0x08001000
def w(a,v):u.mem_write(a,struct.pack('<I',v))
w(0x20006f68,0);w(0x200116b4,0x400);w(0x200116b8,0xc0000000);w(0x200116bc,0x80000)
u.mem_write(0x20006fc4,struct.pack('<8I',0x08000000,0x08004000,0x08008000,0x0800c000,0x08010000,0x08020000,0x08040000,0x08060000))
u.mem_write(0x20006f68+0x3c,struct.pack('<8I',0x4000,0x4000,0x4000,0x4000,0x10000,0x20000,0x20000,0x20000))
sent=[]
def hook(u,a,size,_):
 if a==0x080021bc:
  sent.append(u.reg_read(UC_ARM_REG_R0)&0xff)
  u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,hook)
hdr=bytes([0xf0,0x42,0x23,0,1,0x57])
def call(msg):
 sent.clear();u.mem_write(0x20001000,msg)
 for r,v in [(UC_ARM_REG_R0,0x20001000),(UC_ARM_REG_R1,len(msg)),(UC_ARM_REG_R2,0x20000900),(UC_ARM_REG_R3,0x20000904),(UC_ARM_REG_SP,0x2001f000),(UC_ARM_REG_LR,stop|1)]:u.reg_write(r,v)
 u.emu_start(0x0800246d,stop,count=150000);assert u.reg_read(UC_ARM_REG_PC)==stop,(msg[6],hex(u.reg_read(UC_ARM_REG_PC)))
 return hdr+bytes(sent)
def pkt(*v):return hdr+bytes(v)+b'\xf7'
def u28(v):return [(v>>n)&127 for n in (21,14,7,0)]
def encode(b,i):
 if all(v==b[0] for v in b):return pkt(8,*u28(i),b[0]>>4,b[0]&15)
 out=[]
 for j in range(0,len(b),7):
  seg=b[j:j+7];out.extend([sum((v>>7)<<k for k,v in enumerate(seg)),*(v&127 for v in seg)])
 return pkt(6,*u28(i),*out,sum(out)&127)
assert call(pkt(16,0))==pkt(17,0)
assert call(pkt(2,0))==pkt(3,1,20)
assert call(pkt(0))==pkt(1,1,0,0,8,0,2)
assert call(pkt(4,0,0,*u28(0),*u28(0x80000),0x41,20,*u28(1024)))==pkt(5,0,0)
for i in range(512):
 b=candidate[i*1024:(i+1)*1024];msg=encode(b,i);reply=call(msg)
 if i<511:assert reply==pkt(5,0),(i,reply.hex())
 else:print('last',reply.hex(),'flags',u.mem_read(0x200116af,1).hex(),'result',u.mem_read(0x20000900,8).hex())
assert bytes(u.mem_read(0xc0000000,0x80000))==candidate
assert bytes(u.mem_read(0x08000000,0x80000))==initial
print('PASS: all 512 candidate blocks received by actual M1.20 boot parser, bit-exact RAM image; internal flash unchanged')

sectors=[(0x08000000,0x4000),(0x08004000,0x4000),(0x08008000,0x4000),(0x0800c000,0x4000),(0x08010000,0x10000),(0x08020000,0x20000),(0x08040000,0x20000),(0x08060000,0x20000)]
erased=[];writes=[];CR=0x40023c10;SR=0x40023c0c
def flash_hw_write(u,access,a,n,v,d):
 if a==CR and v&0x10000 and v&2:
  sector=(v>>3)&15;assert sector in (5,6),('Unexpected erase',sector)
  start,size=sectors[sector];u.mem_write(start,b'\xff'*size);erased.append(sector)
 if 0x08000000<=a<0x08080000:
  assert 0x08020000<=a<0x08060000,('Unexpected write',hex(a))
  before=int.from_bytes(u.mem_read(a,n),'little');assert before&v==v,('Non-erased write',hex(a))
  writes.append(a)
def flash_hw_read(u,access,a,n,v,d):
 if a==SR:u.mem_write(SR,b'\0'*4)
u.hook_add(UC_HOOK_MEM_WRITE,flash_hw_write,begin=0x40023000,end=0x40023fff)
u.hook_add(UC_HOOK_MEM_WRITE,flash_hw_write,begin=0x08000000,end=0x0807ffff)
u.hook_add(UC_HOOK_MEM_READ,flash_hw_read,begin=SR,end=SR+3)
def commit():
 replies=[];steps=0
 while u.mem_read(0x200116af,1)!=b'\0':
  sent.clear()
  for r,v in [(UC_ARM_REG_R0,0x20000900),(UC_ARM_REG_R1,0x20000904),(UC_ARM_REG_SP,0x2001f000),(UC_ARM_REG_LR,stop|1)]:u.reg_write(r,v)
  u.emu_start(0x08005f4d,stop,count=8000000)
  assert u.reg_read(UC_ARM_REG_PC)==stop,hex(u.reg_read(UC_ARM_REG_PC))
  steps+=1;assert steps<=32
  if sent:replies.append(bytes(sent))
 assert replies and replies[-1]==b'\x05\x00\xf7',replies
 return replies
r=commit();print('program progress', [x.hex() for x in r], 'erased',erased,'words',len(writes))
assert bytes(u.mem_read(0x08000000,0x80000))==candidate
assert set(erased)=={5,6}
# Repeat same original read-only handshake and forced-transfer using stock image.
erased.clear();writes.clear()
assert call(pkt(16,0))==pkt(17,0)
assert call(pkt(2,0))==pkt(3,1,20)
assert call(pkt(0))==pkt(1,1,0,0,8,0,2)
assert call(pkt(4,0,0,*u28(0),*u28(0x80000),0x41,20,*u28(1024)))==pkt(5,0,0)
for i in range(512):
 b=stock[i*1024:(i+1)*1024];reply=call(encode(b,i))
 if i<511:assert reply==pkt(5,0),(i,reply.hex())
assert bytes(u.mem_read(0xc0000000,0x80000))==stock
r=commit();print('rollback progress', [x.hex() for x in r], 'erased',erased,'words',len(writes))
assert bytes(u.mem_read(0x08000000,0x80000))==stock
assert set(erased)=={5,6}
print('PASS: original bootloader programs candidate and restores original bit-exactly, skips unchanged bootloader/other sectors; flash peripheral modeled only')
