"""R4 persistence and R5 live clock regression. Original hardware callbacks modeled as in test_target.py."""
import re,json,base64,hashlib
from pathlib import Path
src=Path('test_target.py').read_text().split('# Stock selectors')[0]
def source4():
 d=json.loads(re.search('MANIFEST=({.*?});',Path('base-r4.html').read_text())[1])
 data=bytearray(Path('../main-120.vsb').read_bytes())
 for x,v in d['patches']:
  patch=base64.b64decode(v);data[x:x+len(patch)]=patch
 assert hashlib.sha256(data).hexdigest()==d['targetSha']
 return bytes(data),dict(preset_panel_poll=0x8058f0c,preset_panel_create=0x8058d6c,preset_panel_dispatch=0x8058de2)
exec(src.replace("build('../main-120.vsb','target.elf')","source4()"))
def tempo():return int.from_bytes(u.mem_read(0x2000bd0c,2),'little')
def act(k,t):
 click(k,t);click(k,t+200);click(k,t+400);call('preset_panel_poll')
u.mem_write(0x2000bd0c,struct.pack('<H',1200))
u.mem_write(0x2000b992,struct.pack('<H',234))
act(1,100);assert display[-1]=='SAVE' and timers[-1]==0
snapshot=bytes(flash)
act(0,1000);print('R4 load',tempo(),display)
assert display[-1]=='ERR ' and tempo()==3300
exec(src)
flash[:]=snapshot
u.mem_write(0x2000bd0c,struct.pack('<H',1300))
act(0,100);print('current load R4 bank',tempo(),display)
assert display[-1]=='LOAD' and tempo()==1300 and bytes(flash)==snapshot
assert u.mem_read(0x2000b992,2)==struct.pack('<H',234)
act(1,1000);assert display[-1]=='SAVE' and timers[-1]==1000
for t,bpm in enumerate([1200,0,6000,1300]):
 u.mem_write(0x2000bd0c,struct.pack('<H',bpm))
 u.mem_write(0x2000b992,b'\0\0')
 act(0,2000+1000*t)
 assert display[-1]=='LOAD' and tempo()==bpm and u.mem_read(0x2000b992,2)==struct.pack('<H',234)
print('PASS R4 error reproduced, current build recalls R4 preset and overwrites it, live tempo preserved')
