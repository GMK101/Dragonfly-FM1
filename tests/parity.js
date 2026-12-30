// node tests/parity.js path/to/check
const fs = require('node:fs');
const path = require('node:path');
const {execFileSync} = require('node:child_process');
const assert = require('node:assert/strict');
const source = name => fs.readFileSync(path.join(__dirname, '..', 'web', name + '.js'), 'utf8');
const html=fs.readFileSync(path.join(__dirname,'..','Dragonfly.html'),'utf8');
const core=html.split('<script id="core">')[1].split('</script>')[0];
const {pattern,defaults,copyParams} = Function(core + '\nreturn {pattern,defaults,copyParams};')();
const Voice = Function(source('voice') + '\nreturn FluxVoice;')();
const exe = path.resolve(process.argv[2] || (process.platform === 'win32' ? 'check.exe' : 'check'));
const rows = execFileSync(exe, ['--vectors'], {encoding:'utf8', maxBuffer:8*1024*1024}).trim().split(/\r?\n/);
const params = ['root','scale','style','seed','density','evolve','drift','octave','length'];
const fields = ['on','note','accent','slide','gate','chance','ratchet','lock'];
assert.equal(rows.length, 1 + 12*7*6*18);
for (const [index,line] of rows.entries()) {
  const values = line.split(' ').map(Number);
  assert.equal(values.length, 11 + fields.length*16);
  const p = copyParams();
  params.forEach((key,i) => {
    if (index === 0) assert.equal(defaults[key],values[i],key);
    p[key] = values[i];
  });
  if (values[10]) p.edit.forEach((e,i) => Object.assign(e, {
    on:1+i%2, pitch:1+i%13, chance:25*(1+i%4), ratchet:1+i%4,
    accent:2-i%2, lock:[1,40,80,-80,-40][i%5]
  }));
  const steps = pattern(p,values[9]);
  assert.equal(steps.length,16);
  for (const [i,s] of steps.entries()) for (const [j,key] of fields.entries()) {
    const expected = values[11+i*fields.length+j];
    if (s[key] !== expected) assert.fail(`case ${index}, step ${i}, ${key}: C ${expected}, JS ${s[key]}`);
  }
}
assert(defaults.edit.every(e => Object.values(e).every(x => x === 0)));
const bank=JSON.parse(fs.readFileSync(path.join(__dirname,'..','banks.json'),'utf8'));
const factory=execFileSync(exe,['--factory'],{encoding:'utf8'}).trim().split(/\r?\n/);
assert.equal(factory.length,bank.patterns.length*21);
for(const [k,line] of factory.entries()){
  const row=bank.patterns[Math.floor(k/21)], p=copyParams(), data=line.split(' ').map(Number);
  'root scale style seed density evolve swing drift gate length direction rate octave groove'.split(' ').forEach((name,i)=>p[name]=row[i+1]);
  p.scale=Math.floor(k%21/3);p.evolve=(k%3)*50;
  const steps=pattern(p,k%3);
  assert.equal(steps.filter(s=>s.on).length,p.density);
  for(const [i,s] of steps.entries()) for(const [j,key] of fields.entries())
    assert.equal(s[key],data[11+i*8+j],row[0]+' step '+i+' '+key);
}
console.log(factory.length+' matching factory vectors over seven scales and three evolution levels');
console.log(`${rows.length} matching C and JS patterns across all eight step fields`);
for (const rate of [44100, 48000]) {
  const v = new Voice(rate);
  let peak = 0;
  for (let k = 0; k < 128; k++) {
    v.tone(100*(k&1),100*((k>>1)&1),100*((k>>2)&1),100*((k>>3)&1));
    v.trigger(k%2 ? 72 : 24, k&16, k&32, 1600);
    for (let i = 0; i < 1536; i++) peak = Math.max(peak,Math.abs(v.sample()));
  }
  assert(peak > 0.01 && peak <= 0.68);
  for (let i = 0; i < rate/4; i++) v.sample();
  assert.equal(v.sample(),0);
}
console.log('Browser voice output and release passed at 44100 and 48000 Hz');
