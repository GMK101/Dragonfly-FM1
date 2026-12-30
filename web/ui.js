'use strict';
const $=s=>document.getElementById(s);
const notes='C C♯ D D♯ E F F♯ G G♯ A A♯ B'.split(' ');
const p={...copyParams(),volume:45,guide:false};
let play=false,step=-1,bar=0,active=false,ac,node,fallback,analyser;
const lanes=['on','chance','ratchet','accent','lock'], laneNames=['Steps','Chance','Ratchet','Accent','Cutoff lock'];
let lane='on',view=[];
function report(text){$('msg').textContent=text}
function choices(id,labels,offset=0) {
  labels.forEach((l,i)=>$(id).add(new Option(l,i+offset)));
}
choices('root',notes); choices('scale',['Minor','Dorian','Phrygian','Minor pent.','Harmonic min.','Major','Chromatic']);
choices('octave',[1,2,3],1); choices('length',Array.from({length:16},(_,i)=>i+1),1);
choices('direction',['Forward','Reverse','Ping pong','Random']); choices('rate',['1/8','1/16','1/32']);
choices('style',['Techno','Tech House','Acid','Minimal','Electro','Melodic']);
choices('feel',['Sparse','Groove','Busy']); choices('drift',['Tight','Loose','Wild']);
const saved={sound:[],seq:[]};
function makeBank(id) {
  const menu=$(id); menu.innerHTML='';
  const list=id==='sound'?bank.sounds:bank.patterns;
  list.forEach((r,i)=>menu.add(new Option((id==='sound'?'S':'P')+String(i+1).padStart(2,'0')+'  '+r[0],i)));
  saved[id].forEach((r,i)=>menu.add(new Option('◆ '+r.name,'u'+i)));
  const edited=new Option('Custom','custom');edited.disabled=true; menu.add(edited);
}
function loadBank(id,val){
  if(val==='custom')return;
  const sound=id==='sound',keys=sound?soundKeys:seqKeys;
  if(String(val).startsWith('u')){
    const data=saved[id][+val.slice(1)].data;
    keys.forEach(k=>p[k]=data[k]);
    if(sound) p.sound=data.sound;
    else p.edit=data.edit.map(e=>({...e}));
  }else{
    const row=(sound?bank.sounds:bank.patterns)[+val];
    keys.forEach((k,i)=>p[k]=row[i+1]);
    if(sound)p.sound=+val; else p.edit=copyParams().edit;
  }
  if(sound) p.shape=bank.sounds[p.sound][5];
  else if(!p.groove) p.groove=0;
  $(id).value=val;
}
function saveBank(id){
  const name=prompt('Name this '+(id==='sound'?'sound':'pattern'));
  if(!name?.trim())return;
  const keys=id==='sound'?[...soundKeys,'sound']:[...seqKeys,'edit'];
  const data=Object.fromEntries(keys.map(k=>[k,p[k]]));
  const entry=JSON.parse(JSON.stringify({name:name.trim().slice(0,32),data}));
  const list=saved[id].concat(entry);
  try {localStorage.setItem('gmk-dragonfly.1.'+id,JSON.stringify(list))}
  catch{report('Browser storage unavailable. Save cancelled.');return}
  saved[id]=list; makeBank(id); $(id).value='u'+(list.length-1);
  report('Saved '+entry.name+' in this browser.');
}
for(const id of ['seq','sound']){
  try{
    const raw=localStorage.getItem('gmk-dragonfly.1.'+id)??localStorage.getItem('gmk-pod-mini.1.'+id);
    const entries=JSON.parse(raw);if(Array.isArray(entries))saved[id]=entries;
  }catch{}
  makeBank(id);loadBank(id,'0');
  $(id).onchange=()=>{loadBank(id,$(id).value);refresh();report(id==='sound'?'Sound loaded. Your pattern is unchanged.':'Pattern loaded. Sound and tempo are unchanged.')};
}
$('saveSound').onclick=()=>saveBank('sound'); $('saveSeq').onclick=()=>saveBank('seq');
const lastSound=Object.fromEntries(soundKeys.map(k=>[k,p[k]]));
const knobs={};
function change(key,val){
  if((key==='style'||key==='seed') && p[key]!==val)p.groove=0;
  p[key]=val;
  if(key==='feel')p.density=[5,8,13][val];
  if(soundKeys.includes(key))$('sound').value='custom';
  if(seqKeys.includes(key)||key==='feel')$('seq').value='custom';
  refresh();
}
const controls=['root','scale','octave','rate','direction','length','gate','style','feel','drift','seed','bpm','volume'];
for(const key of controls){
  const el=$(key);
  el[el.type==='range'?'oninput':'onchange']=()=>{
    let value=Number(el.value);
    if(el.type==='number')value=el.value===''?p[key]:Math.max(+el.min,Math.min(+el.max,Math.round(value)));
    change(key,value);
  };
}
$('guide').onchange=()=>change('guide',$('guide').checked);
$('generate').onclick=()=>{p.groove=0;p.seed=1+(p.seed-1+137)%9999;p.edit=copyParams().edit;change('seed',p.seed);report('New line · Seed '+p.seed+' · Sound unchanged.')};
$('clear').onclick=()=>{p.edit=copyParams().edit;$('seq').value='custom';refresh();report('Painted changes cleared. The generator is active.')};
function arc(deg){
  const r=31,rad=x=>x*Math.PI/180,pt=a=>[42+r*Math.sin(rad(a)),42-r*Math.cos(rad(a))].join(' ');
  return 'M '+pt(-136)+' A 31 31 0 '+(deg>44?1:0)+' 1 '+pt(deg);
}
function dial(key,title,min,max,rack) {
  const el=document.createElement('div'), color=rack==='rhythm'?'#5be2b3':'#5dc2ee';
  el.className='knob';el.tabIndex=0; el.setAttribute('role','slider');el.setAttribute('aria-label',title);
  el.setAttribute('aria-valuemin',min);el.setAttribute('aria-valuemax',max);
  let ticks='';for(let i=0;i<=20;i++)ticks+='<path d="M42 5v'+(i%5?2:4)+'" stroke="#849392" transform="rotate('+(-136+13.6*i)+' 42 42)"/>';
  el.innerHTML='<svg viewBox="0 0 84 84"><defs><linearGradient id="g'+key+'" x2="0.28" y2="1"><stop stop-color="#566062"/><stop offset="1" stop-color="#1b2124"/></linearGradient></defs>'+ticks+
    '<path d="'+arc(136)+'" fill="none" stroke="#141a1c" stroke-width="4"/><path class="val" fill="none" stroke="'+color+'" stroke-linecap="round" stroke-width="3"/>'+
    '<circle cx="42" cy="43" r="26" fill="#111617"/><circle cx="42" cy="41" r="24" fill="url(#g'+key+')" stroke="#61696a"/><circle cx="42" cy="41" r="20" fill="#252c2e"/>'+
    '<path class="needle" d="M42 21V32" stroke="#f6f9f6" stroke-width="3" stroke-linecap="round"/></svg><b>'+title+'</b><output></output>';
  $(rack).appendChild(el);
  const set=x=>change(key,Math.min(max,Math.max(min,Math.round(x))));
  let y0=0,v0;
  el.onpointerdown=e=>{el.setPointerCapture(e.pointerId); el.focus({preventScroll:true}); y0=e.clientY;v0=p[key]};
  el.onpointermove=e=>{if(el.hasPointerCapture(e.pointerId))set(v0+(y0-e.clientY)*(max-min)/(e.ctrlKey||e.metaKey?960:120))};
  el.onwheel=e=>{e.preventDefault();set(p[key]-Math.sign(e.deltaY)*(max===100?2:1))};
  el.ondblclick=()=>set(lastSound[key]??defaults[key]);
  el.onkeydown=e=>{
    if(!['ArrowRight','ArrowLeft','ArrowUp','ArrowDown','Home','End'].includes(e.key))return;
    e.preventDefault();set(e.key==='Home'?min:e.key==='End'?max:p[key]+(['ArrowUp','ArrowRight'].includes(e.key)?1:-1));
  };
  knobs[key]=()=>{
    const v=p[key],a=-136+(v-min)*272/(max-min);
    el.setAttribute('aria-valuenow',v);
    el.querySelector('.val').setAttribute('d',arc(a));
    el.querySelector('.needle').setAttribute('transform','rotate('+a+' 42 42)');
    el.querySelector('output').textContent=v+(key==='density'?' / 16':key==='bpm'?'':'%');
  };
}
for(const [k,t,a,b] of [['density','Density',0,16],['evolve','Evolve',0,100],['swing','Swing',0,100],['bpm','Tempo',90,160]])dial(k,t,a,b,'rhythm');
for(const k of soundKeys)dial(k,k[0].toUpperCase()+k.slice(1),0,100,'tone');
function div(target,cls=''){const el=document.createElement('div');el.className=cls;target.appendChild(el);return el;}
const cols=[],slots=[],ix=[],labels=[];
for(let n=12;n>=0;n--)labels[n]=div($('pitchlabels'));
for(let i=0;i<16;i++){
  const col=div($('matrix'),'column');cols.push(col);
  for(let n=12;n>=0;n--){
    const sq=div(col,'sq');sq.dataset.i=i;sq.dataset.n=n;
  }
  const number=div($('indices'));number.textContent=String(i+1).padStart(2,'0');ix.push(number);
  const slot=document.createElement('button');slot.dataset.i=i;slots.push(slot);$('lanes').appendChild(slot);
}
lanes.forEach((key,i)=>{
  const b=document.createElement('button');b.textContent=laneNames[i];b.onclick=()=>{lane=key;draw()};$('tabs').appendChild(b);
});
const screens=[...$('screens').querySelectorAll('canvas')];
function showScreens(open) {
  $('screens').hidden=!open;
  $('screensToggle').setAttribute('aria-expanded',String(open));
  if(open&&view.length)cursor();
}
$('screensToggle').onclick=()=>showScreens($('screens').hidden);
showScreens(location.hash==='#screens'||window.innerWidth>=900);
function updateScreens(){
  const logo=$('brandFly').getContext('2d');
  logo.clearRect(0,0,186,138);
  dragonflyBody(logo,93,57,.84,'#70efd1','#f3ffed','#283133',
      i=>i===step?'#ffad65':i<8?'#70efd1':'#63c6f0');
  if($('screens').hidden)return;
  const name=id=>$(id).selectedOptions[0]?.textContent||'Custom';
  const state={...p,steps:view,step,pitch:notes[p.root],root:p.root,tonic:12*(p.octave+1)+p.root,
    scale:scales[p.scale],mode:['MINOR','DORIAN','PHRYGIAN','MIN PENT','HARM MIN','MAJOR','CHROMATIC'][p.scale],
    sound:name('sound'),pattern:name('seq')};
  screens.forEach((canvas,i)=>dragonflyLCD(canvas,i,state));
}
function cursor(){
  updateScreens();
  for(let i=0;i<16;i++){cols[i].classList.toggle('now',i===step);cols[i].classList.toggle('skipped',i===step&&!active);ix[i].classList.toggle('now',i===step)}
  $('counter').textContent='Cycle '+String(bar+1).padStart(2,'0');
}
function draw(){
  view=pattern(p,bar);
  const tonic=12*(p.octave+1)+p.root;
  const allowed=n=>n===12||scales[p.scale].includes(n);
  const label=n=>notes[(p.root+n)%12]+(p.octave+Math.floor((p.root+n)/12));
  labels.forEach((el,n)=>{el.textContent=allowed(n)?label(n):'';el.className=n%12===0?'note-lit':''});
  view.forEach((s,i)=>{
    const col=cols[i],tail=i>=p.length;
    col.classList.toggle('past',tail);
    for(let n=0;n<=12;n++){
      const el=col.children[12-n],hit=s.on&&s.note===tonic+n;
      el.className='sq'+(allowed(n)?'':' out')+(hit?' hit'+(s.accent?' acc':''):'');
      el.title='Step '+(i+1)+' · '+label(fluxSnap(p.scale,n));
    }
    const val=s[lane],slot=slots[i];
    slot.disabled=tail;
    slot.className=(s.on&&(lane==='chance'?val<100:lane==='ratchet'?val>1:!!val)?'active':'')+(tail?' past':'');
    slot.textContent=lane==='on'||lane==='accent'?(val?'●':'·'):lane==='lock'&&val>0?'+'+val:val;
    slot.setAttribute('aria-label','Step '+(i+1)+' '+lane+' '+val);
  });
  [...$('tabs').children].forEach((b,i)=>b.setAttribute('aria-pressed',lanes[i]===lane));
  cursor();
}
function edit(i,key,val){
  p.edit[i][key]=val;
  $('seq').value='custom';draw();send(false);
}
function cycle(i){
  const s=view[i];
  if(lane==='on'||lane==='accent')return s[lane]?1:2;
  if(lane==='chance')return s.chance===25?100:s.chance-25;
  if(lane==='ratchet')return s.ratchet%4+1;
  return ({0:40,40:80,80:-80,'-80':-40,'-40':1})[s.lock];
}
for(const kind of ['matrix','lanes']){
  const parent=$(kind);let last='',paint=0;
  const apply=(el,first)=>{
    if(!el||!parent.contains(el)||el.dataset.i===undefined)return;
    const i=+el.dataset.i, n=+el.dataset.n, token=i+'/'+n;
    if(i>=p.length||last===token)return;
    last=token;
    if(kind==='matrix'){p.edit[i].on=2;edit(i,'pitch',n+1);}
    else{if(first)paint=cycle(i);edit(i,lane,paint);}
  };
  parent.onpointerdown=e=>{if(e.button!==0)return;e.preventDefault();parent.setPointerCapture(e.pointerId);last='';apply(e.target,true)};
  parent.onpointermove=e=>{if(parent.hasPointerCapture(e.pointerId))apply(document.elementFromPoint(e.clientX,e.clientY),false)};
  parent.oncontextmenu=e=>{e.preventDefault();if(e.target.dataset.i!==undefined){const i=+e.target.dataset.i;if(kind==='matrix')p.edit[i].on=0;edit(i,kind==='matrix'?'pitch':lane,0)}};
}
slots.forEach((b,i)=>b.onclick=e=>{if(e.detail===0)edit(i,lane,cycle(i))});
function send(restart=false){
  const params={p,play,restart};
  if(node?.port)node.port.postMessage(params);
  if(fallback)fallback.set(params);
}
function refresh(){
  for(const k of controls)$(k).value=k==='feel'?(p.density<7?0:p.density<=10?1:2):p[k];
  $('gateText').textContent=p.gate+'%';$('guide').checked=p.guide;
  Object.values(knobs).forEach(fn=>fn());draw();send();
}
function position([i,b,hit]){
  if(!play)return;
  const change=b!==bar;step=i;bar=b;active=hit;
  if(change)draw();else cursor();
}
async function startAudio(){
  if(!ac)ac=new AudioContext({latencyHint:'interactive'});
  await ac.resume();
  if(node)return;
  try{
    const code=$('core').textContent+
    '\nregisterProcessor("dragonfly", class extends AudioWorkletProcessor { constructor(){super();this.player=new FluxPlayer(sampleRate, msg=>this.port.postMessage(msg));this.port.onmessage=e=>this.player.set(e.data)} process(_,outputs){this.player.render(outputs[0][0]);return true;} });';
    const local=location.protocol==='file:';
    const url=local?'data:text/javascript;charset=utf-8,'+encodeURIComponent(code):
      URL.createObjectURL(new Blob([code],{type:'text/javascript'}));
    try{await ac.audioWorklet.addModule(url)}finally{if(!local)URL.revokeObjectURL(url)}
    node=new AudioWorkletNode(ac,'dragonfly',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[1]});
    node.port.onmessage=e=>position(e.data);
  }catch(err){
    fallback=new FluxPlayer(ac.sampleRate,position);
    node=ac.createScriptProcessor(1024,0,1);
    node.onaudioprocess=e=>fallback.render(e.outputBuffer.getChannelData(0));
  }
  analyser=ac.createAnalyser();analyser.fftSize=1024;node.connect(analyser).connect(ac.destination);
}
async function toggle(){
  if($('play').disabled)return;$('play').disabled=true;
  try{
    if(!play)await startAudio();
    play=!play;bar=0;step=-1;
    $('play').innerHTML=play?'<span>■</span> Stop':'<span>▶</span> Play';$('play').classList.toggle('live',play);
    send(play);draw();report(play?'Running · Change the sound or paint a step.':'Stopped · Play restarts at the first step.');
    if(!play)setTimeout(()=>{if(!play)ac.suspend()},130);
  }catch(e){report('Audio unavailable. Open the downloaded file in Chrome or Edge.')}
  finally{$('play').disabled=false}
}
$('play').onclick=toggle;
$('restart').onclick=()=>{bar=0;step=-1;draw();send(true);report('Sequence reset to cycle one.')};
document.addEventListener('keydown',e=>{if(e.code==='Space'&&!e.repeat&&!e.target.closest('input,select,button')){e.preventDefault();toggle()}});
$('help').onclick=()=>{$('manual').hidden=!$('manual').hidden;$('help').setAttribute('aria-expanded',!$('manual').hidden)};
$('midi').onclick=()=>{
  const a=document.createElement('a'), url=URL.createObjectURL(new Blob([midiFile(p)],{type:'audio/midi'}));
  a.href=url;a.download='Dragonfly-'+p.seed+'-'+p.bpm+'bpm.mid';a.click();setTimeout(()=>URL.revokeObjectURL(url),3000);
  report('MIDI · One cycle, including all active steps.');
};
const ctx=$('wave').getContext('2d'), samples=new Float32Array(1024);
function scope(){
  if(play&&analyser)analyser.getFloatTimeDomainData(samples);else samples.fill(0);
  ctx.clearRect(0,0,340,82);ctx.lineWidth=1;ctx.strokeStyle='#253736';ctx.beginPath();
  for(let x=0;x<340;x+=34){ctx.moveTo(x,0);ctx.lineTo(x,82)}
  for(let y=1;y<82;y+=20){ctx.moveTo(0,y);ctx.lineTo(340,y)}ctx.stroke();
  ctx.beginPath();ctx.strokeStyle='#5be2b3';ctx.lineWidth=2;for(let i=0;i<340;i++)ctx.lineTo(i,41-samples[3*i]*40);ctx.stroke();
  if(play)requestAnimationFrame(scope);else setTimeout(scope,160);
}
refresh();scope();
