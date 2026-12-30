"""Full patched main/stock routines in Cortex-M4 emulator. Hardware, DSP and RTOS are mocked.
Checks no writes outside proposed two sectors, no writes on boot, panel gestures,
stock getter/setter routes, flash transaction, stack bound and rejection paths."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB, UC_MODE_MCLASS, UC_HOOK_CODE
from unicorn.arm_const import *
import struct
from build_candidate import build
rom,sym=build('../main-120.vsb','target.elf')
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS)
u.mem_map(0x08000000,0x80000);u.mem_write(0x08000000,rom[256:]);u.mem_map(0x20000000,0x20000);u.mem_map(0xc0680000,0x100000);u.mem_map(0x42410000,0x1000);u.mem_map(0xc07f0000,0x1000);u.mem_map(0x40000000,0x1000)
stop=0x08001000;reject_osc=False;usb_seen=[];usb_out=[];usb_accept=1;usb_room=190;notes=[];unit_ptr=0xc06e3000;unit_len=0;unit_slot=1
flash=bytearray(b'\xff'*0x400000);events=[];display=[];timers=[];locked=True;minsp=0x20020000
u.mem_write(0x2000ae88,struct.pack('<I',0x40));u.mem_write(0x2000b4b3,b'\x01');u.mem_write(0x20010534,struct.pack('<I',0x40000000))
DSP={0x803911c,0x80392ec,0x8039350,0x80395c0,0x80396e0,0x80393b4,0x8039c8c,0x8039dfc,0x8039eb8,0x8039f7c,0x803a09c,0x8039860,0x8039998,0x80399e8,0x8039a64,0x8039b84,0x803a6c0,0x803a8e4,0x803a928,0x803a980,0x803abc4,0x803ac08,0x803ac4c,0x803ad68,0x803afac,0x803aff0,0x803b034,0x8030a94,0x80308a0,0x8030904,0x8030e04,0x802f60c,0x802f660,0x802f680,0x802f6ac}
def ret(v=0):
 u.reg_write(UC_ARM_REG_R0,v&0xffffffff);u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
def hook(u,a,size,_):
 global locked,minsp
 minsp=min(minsp,u.reg_read(UC_ARM_REG_SP))
 if a not in DSP|{0x80207a4,0x80273d0,0x8033e08,0x802e920,0x80328d8,0x8020e28,0x8020e6c,0x8026590,0x80265b4,0x80265f0,0x8026698,0x8020932,0x802cc18,0x8033bfc,0x8033b30,0x802b718,0x802caa0,0x802caac,0x802c748,0x80306dc,0x8030760,0x8030628,0x802a994,0x802aa6e,0x8029fd0,0x802a04c}:return
 r0,r1,r2,r3=[u.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3)]
 if a==0x80207a4:
  assert (r0,r1,r2,r3) in ((0x2000cf08,0x518,255,0x8032dc9),(0x2000cef8,0x528,255,0x8032dc9),(0x2000ced8,0x548,255,0x8032dc9));events.append(('create',r0,r1));ret(0x2000d3e8);return
 if a==0x80273d0:ret(3);return
 if a==0x8033e08:events.append(('stock',bytes(u.mem_read(r0,3))));ret();return
 if a==0x802e920:
  display.append(bytes(u.mem_read(r0,r1)).decode('ascii','replace'))
  timers.append(r3)
  return  # run native display routine
 if a==0x802cc18:raise AssertionError('Unexpected MIDI feedback dispatch from recall')
 if a==0x802b718:usb_seen.append(r1&255);ret(usb_accept);return
 if a==0x80306dc:notes.append(('on',r0,r1));ret();return
 if a==0x8030760:notes.append(('off',r0));ret();return
 if a==0x8030628:notes.append(('rib',r0));ret();return
 if a==0x802a994:ret(unit_ptr if r0==unit_slot else 0);return
 if a==0x802aa6e:ret(unit_len if r0==unit_slot else 0);return
 if a in (0x8029fd0,0x802a04c):ret(0);return
 if a==0x802caa0:ret(1);return
 if a==0x802caac:ret(usb_room);return
 if a==0x802c748:
  assert r0==0 and u.reg_read(UC_ARM_REG_SP)>0;bp=u.reg_read(UC_ARM_REG_BASEPRI);assert bp==0x20,hex(bp);usb_out.append(r1&255);ret(1);return
 if a in DSP:
  if a==0x803911c and reject_osc:ret(65535);return
  ret(r0);return
 if a==0x8026590:
  assert r0==0x200104f0 and r3<=16 and 0x30000<=r1 and r1+r3<=0x32000
  u.mem_write(r2,bytes(flash[r1:r1+r3]))
 elif a==0x80265b4:
  assert not locked and r0==0x200104f0 and r3<=16 and 0x30000<=r1 and r1+r3<=0x32000
  data=u.mem_read(r2,r3);assert all((x&y)==y for x,y in zip(flash[r1:r1+r3],data));flash[r1:r1+r3]=data;events.append(('write',r1,r3))
 elif a==0x80265f0:
  assert not locked and r0==0x200104f0 and r1 in (0x30000,0x31000)
  flash[r1:r1+4096]=b'\xff'*4096;events.append(('erase',r1,4096))
 elif a==0x8026698:
  assert r0==0x200104f0 and r1 in (3,8);locked=r1==8;events.append(('protect',r1))
 ret()
u.hook_add(UC_HOOK_CODE,hook)
def call(fn,*args,stack=0x2000d23c):
 a=sym[fn] if isinstance(fn,str) else fn
 for r,v in zip([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3],args):u.reg_write(r,v)
 u.reg_write(UC_ARM_REG_SP,stack);u.reg_write(UC_ARM_REG_LR,stop|1)
 u.emu_start(a|1,stop,count=8000000);assert u.reg_read(UC_ARM_REG_PC)==stop,(fn,hex(u.reg_read(UC_ARM_REG_PC)))
 return u.reg_read(UC_ARM_REG_R0)
def button(k,down,ms):
 u.mem_write(0x40000024,struct.pack('<I',ms*1000));u.mem_write(0x20001000,bytes([0xc0,k,down]));call('preset_panel_dispatch',0x20001000)
def click(k,t):button(k,1,t);button(k,0,t+60)
def type_turn(delta):
 u.mem_write(0x20001000,bytes([0xc1,0,delta&127]));call('preset_panel_dispatch',0x20001000)
def initialize():
 u.mem_write(0x2000d200,b'\0'*4)
 call('preset_panel_create',0x2000ced8,0x548,255,0x8032dc9,stack=0x2001d000)
u.mem_write(0x2000842a,b'\x01');initialize();assert events[-1]==('create',0x2000ced8,0x548);assert u.mem_read(0x2000ced8,4)==b'\0'*4;u.mem_write(0x2000842a,b'\0');initialize();assert events[-1] in (('create',0x2000cf08,0x518),('create',0x2000cef8,0x528));assert not any(e[0] in ('write','erase') for e in events)
# Stock selectors all zero, direct values hold 54 for cutoff, 111 shape, 123 tempo.
u.mem_write(0x2000b9ce,struct.pack('<H',54));u.mem_write(0x2000b992,struct.pack('<H',111));u.mem_write(0x2000bd0c,struct.pack('<H',123))
click(1,100);click(1,300);assert display[-1]=='SP01';type_turn(31);assert display[-1]=='SP32'
button(1,1,500);call('preset_panel_poll');assert not any(x[0]=='erase' for x in events)
button(1,0,560);assert display[-1]=='BUSY'
def expire(ms):
 assert timers[-1]==ms
 base=0x2000b62c
 assert u.mem_read(base+0x132,1)[0]==1
 assert int.from_bytes(u.mem_read(base+0x178,4),'little')==ms
 now=int.from_bytes(u.mem_read(0x40000024,4),'little')
 u.mem_write(base,struct.pack('<I',now))
 for tick in (ms-50,ms+5):
  u.mem_write(0x40000024,struct.pack('<I',now+tick*1000));call(0x802e5d4,0)
  assert u.mem_read(base+0x132,1)[0]==int(tick<ms)
 assert not any(u.mem_read(0x2000ced8+i,1)[0] for i in [15,17,18])
def control():
 before=len(events);type_turn(1);assert events[before:]==[('stock',bytes([0xc1,0,1]))]
minsp=0x20020000;call('preset_panel_poll',stack=0x2000d23c)
print('save display',display[-1],'min stack',hex(minsp))
assert display[-1]=='SAVE' and locked;expire(1000);control()
assert minsp>=0x2000cf08
assert len([e for e in events if e[0]=='erase'])==1
u.mem_write(0x2000b9ce,struct.pack('<H',12));u.mem_write(0x2000b992,struct.pack('<H',22));u.mem_write(0x2000bd0c,struct.pack('<H',33))
initialize();click(0,1000);click(0,1200);type_turn(31);assert display[-1]=='LP32';click(0,1400);call('preset_panel_poll')
assert display[-1]=='LOAD';assert struct.unpack('<H',u.mem_read(0x2000b9ce,2))[0]==54;assert struct.unpack('<H',u.mem_read(0x2000b992,2))[0]==111;assert struct.unpack('<H',u.mem_read(0x2000bd0c,2))[0]==33;expire(1000);control()
# No write while note held. 
click(1,2000);click(1,2200);click(1,2400);u.mem_write(0x2000bd13,b'\x01');before=len(events);call('preset_panel_poll');assert display[-1]=='NOTE';assert not any(x[0] in ('write','erase') for x in events[before:]);u.mem_write(0x2000bd13,b'\0')
# Foreign data anywhere in otherwise blank bank must block first save.
flash[:]=b'\xff'*len(flash);flash[0x30600]=0x42;before=len(events)
click(1,3000);click(1,3200);click(1,3400);call('preset_panel_poll');assert display[-1]=='S-CK';assert flash[0x30600]==0x42;assert not any(x[0] in ('write','erase') for x in events[before:])
print('PASS: full candidate menu, persistent 32nd-slot save/recall, no boot write, foreign data and active note gate; emulated flash and DSP callbacks')
# A sparse custom oscillator at physical slot 2 becomes selector 4 (native lookup).
# Header fingerprint includes size/CRC and identity, not only the name.
flash[:]=b'\xff'*len(flash)
oscbase=0xc06e20c0+0x8ffc
u.mem_write(oscbase,struct.pack('<2I',128,0x12345678))
u.mem_write(oscbase+0x8ff8,struct.pack('<I',1))
u.mem_write(oscbase+8+0x20,b'\x06')
u.mem_write(0x2000b990,struct.pack('<H',4))
for j in range(6):u.mem_write(0x2000b99a+2*j,struct.pack('<H',100+j))
# Save slot P32 after a new successful pair initialization.
click(1,4000);click(1,4200);click(1,4400);call('preset_panel_poll');assert display[-1]=='SAVE'
# Different CRC associated with that compact index -> reject before any setting.
u.mem_write(oscbase+4,struct.pack('<I',0xdeadbeef))
u.mem_write(0x2000b9ce,struct.pack('<H',999))
click(0,5000);click(0,5200);click(0,5400);call('preset_panel_poll')
assert display[-1]=='WAIT' and struct.unpack('<H',u.mem_read(0x2000b9ce,2))[0]==999
# Restore original identity, ensure custom edits and all tested native values recall.
u.mem_write(oscbase+4,struct.pack('<I',0x12345678))
for j in range(6):u.mem_write(0x2000b99a+2*j,struct.pack('<H',1))
click(0,6000);click(0,6200);click(0,6400);call('preset_panel_poll')
assert display[-1]=='LOAD';assert [struct.unpack('<H',u.mem_read(0x2000b99a+2*j,2))[0] for j in range(6)]==list(range(100,106))
print('PASS: custom oscillator six editable params; changed unit identity rejected before applying settings')

# Reject a simulated selector failure, report the exact key. No QSPI changes.
u.mem_write(0x2000b990,b'\x00\x00');reject_osc=True
before=bytes(flash);click(0,7000);click(0,7200);click(0,7400);call('preset_panel_poll')
assert display[-1]=='P-00' and bytes(flash)==before;expire(3000);control()
reject_osc=False
click(0,11000);click(0,11200);click(2,11400);assert display[-1]=='EXIT';expire(500);control()
print('PASS: confirm on release, native display timer and subsequent panel routing, rejection code and cancel')

# ---- r6 ----
# LOAD redraws the page that is open, from live state (here OSC with a known name).
u.mem_write(0x2000b974,bytes([1,0,0]));u.mem_write(0x20001100,b'SAW\0')
u.mem_write(0x2000d778,bytes([0,0,3,0])+struct.pack('<I',0x20001100))
before=len(display);click(0,12000);click(0,12200);click(0,12400);minsp=0x20020000;call('preset_panel_poll',stack=0x2000d23c);print('load+redraw min stack',hex(minsp));assert minsp>=0x2000cfbc
seq=display[before:];print('r6 load display',seq)
assert seq[-1]=='LOAD' and any('SAW' in d for d in seq[:-1]),seq
expire(1000);control()
u.mem_write(0x2000b974,bytes([0,0,0]))
def usb(frame):
 for b in frame:call('preset_usb_byte',0,b)
def reply():
 usb_out.clear();call('preset_panel_poll');return bytes(usb_out)
HDR=bytes([0xf0,0x7d,0x4d,0x4b,0x31])
def pack(b):
 o=bytearray()
 for i in range(0,len(b),7):
  q=b[i:i+7];o.append(sum(((x>>7)&1)<<k for k,x in enumerate(q)));o+=bytes(x&127 for x in q)
 return bytes(o)
def unpack(b):
 o=bytearray();i=0
 while i<len(b):
  m=b[i];i+=1;q=b[i:i+7];i+=len(q);o+=bytes(x|(((m>>k)&1)<<7) for k,x in enumerate(q))
 return bytes(o)
# Every byte reaches the stock parser; Korg frames are not taken.
usb_seen.clear();korg=bytes([0xf0,0x42,0x30,0,1,0x57,0x19,4,0,0xf7]);usb(korg);assert bytes(usb_seen)==korg and reply()==b''
r=None;usb(HDR+bytes([1,0,0xf7]));r=reply();assert r==HDR+bytes([0x41,0,0,1,7,32,112,5,0xf7]),r.hex()
# Backup slot 32 (saved earlier with a custom oscillator), clear, restore, compare.
usb(HDR+bytes([1,1,31,0xf7]));r=reply();assert r[:9]==HDR+bytes([0x41,1,0,31]) and len(r)==138,r[:12].hex()
rec=unpack(r[9:-1]);assert rec[:6]==b'NPS1\x1f\x01'
writes=len([e for e in events if e[0] in('write','erase')])
usb(HDR+bytes([1,3,31,0xf7]));r=reply();assert r==HDR+bytes([0x41,3,0,31,0xf7]),r.hex()
usb(HDR+bytes([1,1,31,0xf7]));r=reply();assert r==HDR+bytes([0x41,1,1,31,0xf7])
usb(HDR+bytes([1,2,31])+pack(rec)+b'\xf7');minsp=0x20020000;usb_out.clear();call('preset_panel_poll',stack=0x2000d23c);r=bytes(usb_out);print('restore min stack',hex(minsp));assert minsp>=0x2000cf40;assert r==HDR+bytes([0x41,2,0,31,0xf7]),r.hex()
usb(HDR+bytes([1,1,31,0xf7]));r=reply();assert unpack(r[9:-1])==rec
assert all(0x30000<=e[1]<0x32000 for e in events if e[0] in('write','erase')) and locked
# Writes wait while a note is held; reads still work. Menu open answers MENU.
u.mem_write(0x2000bd13,b'\x01');before=len(events)
usb(HDR+bytes([1,3,31,0xf7]));r=reply();assert r[:8]==HDR+bytes([0x41,3,2]) and r[9:13]==b'NOTE' and not any(e[0] in('write','erase') for e in events[before:])
u.mem_write(0x2000bd13,b'\0')
click(1,13000);click(1,13200)
usb(HDR+bytes([1,1,0,0xf7]));r=reply();assert r[9:13]==b'MENU',r.hex()
click(2,13400);expire(500)
# USB busy: reply waits for room, request is not executed twice.
usb_room=2;usb(HDR+bytes([1,3,31,0xf7]));assert reply()==b'';nb=len([e for e in events if e[0]=='erase'])
usb_room=190;assert reply()==HDR+bytes([0x41,3,0,31,0xf7]);assert len([e for e in events if e[0]=='erase'])==nb
# A byte refused by the stock parser is not taken either.
usb_accept=0;usb(HDR+bytes([1,0,0xf7]));usb_accept=1;assert reply()==b''
print('PASS r6: LOAD redraws the open page; MK1 SysEx info/backup/clear/restore through the real hooks, busy/menu gates, USB room wait')

# ---- r7 ----
# Unit image read through MK1 (Korg slot getters stubbed with an image in SDRAM)
import zlib
img=bytes((i*7+(i>>5))&255 for i in range(5252));u.mem_write(unit_ptr,img);unit_len=len(img)
usb(HDR+bytes([1,0x10,4,1,0xf7]));r=reply();assert r[:10]==HDR+bytes([0x41,0x10,0,4,1]),r.hex()
L=sum(r[10+i]<<(7*i) for i in range(5));C=sum(r[15+i]<<(7*i) for i in range(5));assert L==len(img) and C==zlib.crc32(img),(L,hex(C))
back=b'';c=0
while True:
 usb(HDR+bytes([1,0x11,4,1,c&127,c>>7,0xf7]));r=reply()
 if r[7]!=0:break
 back+=unpack(r[12:-1]);c+=1
assert back==img and c==(len(img)+111)//112
usb(HDR+bytes([1,0x10,4,0,0xf7]));assert reply()[7]==1
u.mem_write(0xc07f0000,b'\0'*0x1000)  # Korg initialises SDRAM after our task starts
# EG double click: HOLD latches, a new note drops the old one, double click again releases
def at(ms):u.mem_write(0x40000024,struct.pack('<I',ms*1000))
def note_on(n,v=100):call('preset_note_on',n,v)
def note_off(n):call('preset_note_off',n)
notes.clear();note_on(60);note_off(60);assert notes==[('on',60,100),('off',60)]
# long press (tremolo shift) and two long presses never toggle
before=len(display);button(2,1,20000);button(2,0,20800);button(2,1,21000);button(2,0,21600);assert 'HOLD' not in display[before:]
# a single click, or two clicks too far apart, do nothing
button(2,1,22000);button(2,0,22080);button(2,1,22600);button(2,0,22680);assert 'HOLD' not in display[before:]
# click, another key, click: no toggle
button(2,1,23000);button(2,0,23060);button(1,1,23100);button(1,0,23150);button(2,1,23200);button(2,0,23260);assert 'HOLD' not in display[before:]
# double click
button(2,1,24000);button(2,0,24060);button(2,1,24200);button(2,0,24260);assert display[-1]!='HOLD';call('preset_panel_poll');assert display[-1]=='HOLD',display[-3:]
assert ('stock',bytes([0xc0,2,0])) in events[-6:]   # EG events still reach Korg's panel code
notes.clear();note_on(62);note_off(62);assert notes==[('on',62,100)]
note_on(65);note_off(65);assert notes==[('on',62,100),('on',65,100),('off',62)]
note_on(65);assert notes[-2:]==[('off',65),('on',65,100)]; note_off(65)
notes.clear();button(2,1,26000);button(2,0,26060);button(2,1,26200);button(2,0,26260);call('preset_panel_poll');assert display[-1]=='HOFF' and notes==[('off',65)]
notes.clear();note_on(67);note_off(67);assert notes==[('on',67,100),('off',67)]
# touch keyboard: the lift is held back in HOLD, a new touch slides, HOFF lifts
def rib(v):call('preset_ribbon',v)
notes.clear();rib(9000);rib(0);assert notes==[('rib',9000),('rib',0)]
button(2,1,28000);button(2,0,28060);button(2,1,28200);button(2,0,28260);call('preset_panel_poll');assert display[-1]=='HOLD'
notes.clear();rib(9000);rib(0);rib(12000);rib(0);assert notes==[('rib',9000),('rib',12000)]
button(2,1,29000);button(2,0,29060);button(2,1,29200);button(2,0,29260);call('preset_panel_poll');assert display[-1]=='HOFF' and notes[-1]==('rib',0)
# EG held + TYPE back (as on mkII): toggles, the TYPE step does not reach Korg, the EG release is not a click
before=len(events);button(2,1,30000);type_turn(-1);button(2,0,30500);call('preset_panel_poll');assert display[-1]=='HOLD'
assert ('stock',bytes([0xc1,0,127])) not in events[before:]
button(2,1,31000);type_turn(1);assert ('stock',bytes([0xc1,0,1])) in events[-3:];type_turn(-1);button(2,0,31400);call('preset_panel_poll');assert display[-1]=='HOFF'
# EG inside the LOAD menu cancels the menu and is not counted as a click
click(0,27000);click(0,27200);button(2,1,27400);button(2,0,27460);assert display[-1]=='EXIT';button(2,1,27600);button(2,0,27660);assert display[-1]=='EXIT'
print('PASS r7: unit image read via MK1 (exact bytes and CRC), EG double-click HOLD on/off (long press left to the tremolo shift), latched notes released on new note and on exit, touch keyboard held too, EG held + TYPE back as on mkII')
