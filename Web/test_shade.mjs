import assert from 'node:assert/strict';
import {ShadeController} from './shade-logic.js';
let time=100;
const sample=(value,read='OK',mode='serial')=>({mode,port:'COM10',server_time:time,channels:{light:{time:time++,value,read}}});
const c=new ShadeController();
c.update(sample(90));assert.equal(c.target,0);
c.update(sample(130));assert.equal(c.target,0);
c.update(sample(100));assert.equal(c.target,1);
c.update(sample(300),.6);assert.equal(c.target,.6);assert.equal(c.valid,false);
c.update(sample(1600),.6);c.update(sample(1800),.6);c.update(sample(1700),.6);assert.equal(c.target,0);
for(const value of [0,89,131,300,1599,1801,2047]){
  assert.equal(globalThis.getLightLevel({value,read:'OK'}).kind,'offline');
}
for(const value of [90,130])assert.equal(globalThis.getLightLevel({value,read:'OK'}).kind,'bright');
for(const value of [1600,1800])assert.equal(globalThis.getLightLevel({value,read:'OK'}).kind,'dark');
const duplicate=sample(100);
const d=new ShadeController();d.update(duplicate);d.update(duplicate);d.update(duplicate);assert.equal(d.count,1);assert.equal(d.target,0);
d.update(sample(100));d.update(sample(100));assert.equal(d.target,1);
d.update(sample(null,'TIMEOUT'),.4);assert.equal(d.valid,false);assert.equal(d.target,.4);
d.update(sample(100),.4);assert.equal(d.target,.4);
d.update(sample(100),.4);assert.equal(d.target,.4);
d.update(sample(100),.4);assert.equal(d.target,1);
const old=sample(100);old.server_time+=6;d.update(old,.65);assert.equal(d.valid,false);assert.equal(d.target,.65);
d.update(sample(500,'OK','demo'),.65);assert.equal(d.target,.65);
console.log('PASS shade thresholds, three-sample confirmation, duplicate polls, invalid/stale pause, source switching');
