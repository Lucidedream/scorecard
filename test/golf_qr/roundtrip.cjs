'use strict';
const fs=require('node:fs'),vm=require('node:vm'),assert=require('node:assert/strict'),cp=require('node:child_process');
const html=fs.readFileSync(process.argv[3],'utf8');
const source=html.match(/<script id="report-code">([\s\S]*?)<\/script>/)[1];
const context={module:{exports:{}},atob,btoa,TextDecoder,Uint8Array,Date};vm.runInNewContext(source,context);
const api=context.module.exports;
for(const players of [1,4])for(const holes of [9,18]) {
  const fixture=JSON.parse(cp.execFileSync(process.argv[2],[String(players),String(holes)],{encoding:'utf8'}));
  const decoded=JSON.parse(JSON.stringify(api.decode(fixture.link.split('#')[1])));
  const expected=fixture.round;
  for(const key of ['course','dateYmd','holeCount','nines','nineNames','par','si'])assert.deepEqual(decoded[key],expected[key],key);
  for(let p=0;p<players;p++) {
    const actual=decoded.players[p],original=expected.players[p];
    for(const key of ['slot','name','tee','holes'])assert.deepEqual(actual[key],original[key],key);
    assert.deepEqual(JSON.parse(JSON.stringify(api.stats(decoded,actual))),original.stats,'GolfStats totals');
  }
  const csv=api.csv(decoded);assert.equal(csv.split('\r\n')[0],api.CSV_HEADER);assert.equal(csv.split('\r\n').length,players*holes+2);
  assert(!csv.includes('undefined'));assert(!csv.includes('NaN'));
  assert(api.summary(decoded).includes(expected.course));
  console.log(`${players} players / ${holes} holes: ${fixture.bytes} binary bytes, ${fixture.link.length} URL bytes, QR v${fixture.version}, ${Math.floor(480/(17+4*fixture.version+8))} px/module at 480px`);
  const encoded=fixture.link.split('#')[1];
  for(let n=1;n<encoded.length;n++)assert.throws(()=>api.decode(encoded.slice(0,n)),'truncation');
  assert.throws(()=>api.decode(encoded+'AAAA'),'trailing data');
}
for(const invalid of ['', '#', 'abc=', '!!!!','A','_w'])assert.throws(()=>api.decode(invalid));
const fixture=JSON.parse(cp.execFileSync(process.argv[2],['1','9'],{encoding:'utf8'}));
const raw=Buffer.from(fixture.link.split('#')[1],'base64url');raw[0]=2;assert.throws(()=>api.decode(raw.toString('base64url')));
// Page code is self-contained and all values enter the DOM through textContent.
assert(!/https?:\/\//.test(source));assert(!/innerHTML|document\.write/.test(source));
console.log('Cross-language fields, all GolfStats aggregates, malformed inputs and CSV columns verified.');
// Flags change availability without fabricating source data.
const flagsRaw=Buffer.from(fixture.link.split('#')[1],'base64url');flagsRaw[1]=(flagsRaw[1]&1)|16;
const flagsRound=api.decode(flagsRaw.toString('base64url'));
assert.equal(flagsRound.archived,false);assert.equal(flagsRound.penaltiesRecorded,false);assert.equal(flagsRound.fairwaysRecorded,false);assert.equal(flagsRound.repaired,true);
assert(api.csv(flagsRound).includes('in_progress'));
