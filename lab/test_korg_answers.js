// Real answers of an NTS-1 M1.20 running LAB r6 (log of 30/12/2026): 49h status of OSC 1-2 and an empty slot.
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const h=fs.readFileSync('../web/NTS1-MkI-LAB-Editor-r7.html','utf8');
vm.runInThisContext(h.match(/<script data-part="app" id="protocol">([\s\S]*?)<\/script>/)[1].replace("'use strict';",''));
const hex=s=>s.split(' ').map(x=>parseInt(x,16));
const waves=hex('f0 42 30 00 01 57 49 04 00 00 00 04 02 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 77 61 76 00 65 73 00 00 00 00 00 00 00 00 00 00 06 00 00 00 00 f7');
const drone=hex('f0 42 30 00 01 57 49 04 01 00 00 04 02 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 64 72 6f 00 6e 65 00 00 00 00 00 00 00 00 00 00 06 00 00 00 00 f7');
assert.deepEqual(MK1.slotStatus(waves,4,0),{empty:false,name:'waves'});
assert.deepEqual(MK1.slotStatus(drone,4,1),{empty:false,name:'drone'});
assert.deepEqual(MK1.slotStatus(hex('f0 42 30 00 01 57 49 04 02 f7'),4,2),{empty:true,name:''});
assert.throws(()=>MK1.slotStatus(waves,4,1));
// Start of the real 4Ah dump of OSC 1: one stray byte, then [size=4096][crc] and the header
const dump=hex('f0 42 30 00 01 57 4a 04 00 00 70 00 10 00 00 7c 09 7b 01 6c 04 02 00 00 01 00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 77 61 00 76 65 73 00 00 00 00 00 00 00 00 00 00 06 00 00 00 00 f7');
assert.throws(()=>MK1.slotData(dump,4,0),/incompleta/);
console.log('PASS Korg answers: real 49h names (waves, drone), empty slot, truncated 4Ah recognised as incomplete');
