"""Offline LAB candidate builder. NOT FOR HARDWARE until integration/rollback review.
Requires original VSB supplied by owner, does not redistribute Korg firmware."""
from pathlib import Path
from elftools.elf.elffile import ELFFile
import argparse,hashlib,struct
BASE=0x08000000; START=0x58000; EXPECT="2b2aa6cc84d74edce38f017f74714a260ec0dd1f9b33b521fb4440a5ca5b4302"
def sha(b):return hashlib.sha256(b).hexdigest()
def sum16(b):return sum(x[0] for x in struct.iter_unpack('<H',b))&0xffff
def branch(p,t,link=True):
 delta=t-p-4
 assert delta%2==0 and -(1<<24)<=delta<(1<<24)
 s=(delta>>24)&1;j1=1^s^((delta>>23)&1);j2=1^s^((delta>>22)&1)
 return struct.pack('<HH',0xf000|s<<10|((delta>>12)&1023),(0xd000 if link else 0x9000)|j1<<13|j2<<11|((delta>>1)&2047))
def build(src,elf):
 raw=Path(src).read_bytes();assert len(raw)==0x80100 and sha(raw)==EXPECT,'Exact unmodified M1.20 required'
 stock=raw[256:];assert sum16(stock)==0
 with open(elf,'rb') as f:
  e=ELFFile(f);assert e['e_machine']=='EM_ARM';sec=e.get_section_by_name('.text');assert sec['sh_addr']==BASE+START;blob=sec.data()
  assert all(s.name=='.text' or not(s['sh_flags']&2 and s['sh_size']) for s in e.iter_sections())
  sym={s.name:s['st_value']&~1 for s in e.get_section_by_name('.symtab').iter_symbols() if s['st_info']['type']=='STT_FUNC'}
 out=bytearray(stock);end=START+len(blob);balance=(end+1)&~1
 assert balance+2<=0x5c000 and stock[START:balance+2]==b'\xff'*(balance+2-START)
 out[START:end]=blob
 hook=[(0x0337b0,0x080207a4,'preset_panel_create'),(0x033168,0x08033e08,'preset_panel_dispatch'),(0x033060,0x080328d8,'preset_panel_poll'),(0x02cbae,0x0802b718,'preset_usb_byte'),(0x02b7ca,0x080306dc,'preset_note_on'),(0x02b7c2,0x08030760,'preset_note_off'),(0x02dc42,0x080306dc,'preset_note_on'),(0x02dc58,0x08030760,'preset_note_off'),(0x02d9b2,0x08030628,'preset_ribbon',False)]
 for h in hook:
  off,orig,name=h[:3];link=h[3] if len(h)>3 else True
  assert stock[off:off+4]==branch(BASE+off,orig,link),f'Unexpected call {off:x}'
  out[off:off+4]=branch(BASE+off,sym[name],link)
 struct.pack_into('<H',out,balance,(0xffff-sum16(out))&0xffff)
 assert sum16(out)==0 and out[:0x20000]==stock[:0x20000]
 # Full immutable panel image and stock version/marker.
 assert out[0x51db4:0x51db4+7825]==stock[0x51db4:0x51db4+7825]
 assert out[0x7fc00:0x80000]==stock[0x7fc00:0x80000]
 ranges=[(START,balance+2)]+[(h[0],h[0]+4) for h in hook]
 assert all(a==b or any(l<=i<r for l,r in ranges) for i,(a,b) in enumerate(zip(stock,out)))
 return raw[:256]+out,sym
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('original');p.add_argument('--elf',default='target.elf');p.add_argument('--out',default='M120-Preset-OFFLINE-CANDIDATE.vsb');a=p.parse_args()
 data,sym=build(a.original,a.elf);Path(a.out).write_bytes(data);print('OFFLINE CANDIDATE: not approved for hardware. SHA256',sha(data))
