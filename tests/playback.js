// Offline audio and MIDI checks. Run with Node 18 or newer.
const fs=require('node:fs'), path=require('node:path'), assert=require('node:assert/strict');
const base=path.resolve(__dirname,'..');
const page=fs.readFileSync(path.join(base,'Dragonfly.html'),'utf8');
const core=page.split('<script id="core">')[1].split('</script>')[0];
const midi=fs.readFileSync(path.join(base,'web','midi.js'),'utf8');
const {FluxPlayer,copyParams,midiFile,fluxOrder,fluxSpan}=Function(core+'\n'+midi+
  '\nreturn {FluxPlayer,copyParams,midiFile,fluxOrder,fluxSpan};')();
const bank=JSON.parse(fs.readFileSync(path.join(base,'banks.json'),'utf8'));
const seq='root scale style seed density evolve swing drift gate length direction rate octave groove'.split(' ');
let cases=0, peak=0;
for(const rate of [44100,48000]) for(const row of bank.patterns) for(const [i,patch] of bank.sounds.entries()){
  const p=copyParams();
  seq.forEach((k,n)=>p[k]=row[n+1]);
  ['cutoff','resonance','decay','drive'].forEach((k,n)=>p[k]=patch[n+1]);
  p.sound=i;p.shape=patch[5];p.volume=100;
  const steps=[], player=new FluxPlayer(rate,([s])=>steps.push(s));
  player.set({p,play:true,restart:true});
  const out=new Float32Array(256);
  let power=0;
  for(let b=0;b<2000 && steps.length<=fluxSpan(p);b++){
    player.render(out);
    for(const x of out){peak=Math.max(peak,Math.abs(x));power+=x*x}
  }
  assert(steps.length>fluxSpan(p) && power>1,row[0]+' '+patch[0]);
  steps.forEach((s,n)=>assert.equal(s,fluxOrder(p,n)));
  player.set({p,play:false,restart:false});
  for(let b=0;b<12;b++)player.render(out);
  assert(out.every(x=>x===0));
  const m=Buffer.from(midiFile(p));
  assert.equal(m.toString('ascii',0,4),'MThd');assert.equal(m.readUInt16BE(8),0);
  assert.equal(m.readUInt16BE(12),480);assert.equal(m.readUInt32BE(18),m.length-22);
  assert.equal(m.subarray(-3).toString('hex'),'ff2f00');
  cases++;
}
assert(peak>0.01&&peak<0.7);
console.log(cases+' preset, pattern and sample rate combinations passed. Peak '+peak.toFixed(4));
