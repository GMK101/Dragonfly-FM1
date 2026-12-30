// This clock runs in the audio callback, independent of the display.
function fluxSpan(p){return p.direction===2&&p.length>1?2*p.length-2:p.length;}
function fluxOrder(p,n){
  const k=n%p.length;
  if(p.direction===1) return p.length-1-k;
  if(p.direction===2) {const span=fluxSpan(p), t=n%span;return t<p.length?t:span-t;}
  if(p.direction===3) return hash(n+p.seed*71)%p.length;
  return k;
}
class FluxPlayer {
  constructor(rate, report) {
    this.rate=rate; this.report=report; this.p=defaults;
    this.running=false; this.dirty=true; this.reset();
  }
  reset() {
    this.bar=0; this.count=0; this.step=-1; this.phase=0; this.limit=0;
    this.voice=new FluxVoice(this.rate); this.gain=0; this.click=0; this.offset=0;
  }
  set({p,play,restart}) {
    if(restart || (play&&!this.running)) this.reset();
    this.p=p; this.running=play; this.dirty=true;
  }
  tone(){
    const p=this.p;
    this.voice.shape=p.shape ?? (p.sound<6 ? p.sound : 0);
    this.voice.tone(Math.max(0,Math.min(100,p.cutoff+this.offset/2)),p.resonance,p.decay,p.drive);
  }
  next() {
    const p=this.p, n=this.count, bar=Math.floor(n/fluxSpan(p));
    this.count=(n+1)>>>0;
    this.step=fluxOrder(p,n);
    if(bar!==this.bar||!n||this.dirty){this.steps=pattern(p,bar); this.dirty=false;}
    this.bar=bar;
    if(!(n&1)){
      this.stride=p.bpm*(p.rate===2?200:100);
      this.unit=this.rate*(p.rate===0?30:15);
      this.limit=this.unit*(100+(p.swing>>1));
    } else this.limit=this.unit*200-this.limit;
    const s=this.hit=this.steps[this.step];
    this.duration=Math.trunc(this.limit/this.stride);
    const active=!!s.on && hash(n*79+p.seed*373)%100<s.chance;
    this.offset=active?s.lock:0;
    this.tone();
    this.repeats=active?s.ratchet:0;
    this.eventFrame=this.rep=0;
    if(n%(2<<p.rate)===0&&p.guide){this.click=1; this.clickPhase=0;}
    this.report([this.step,this.bar,active]);
  }
  render(out) {
    const p=this.p, live=p.density||p.edit.some(x=>x.on===2), target=this.running?p.volume/100:0;
    this.tone();
    for(let i=0;i<out.length;i++){
      if(this.running){
        if(this.phase>=this.limit){this.phase-=this.limit; this.next();}
        if(this.rep<this.repeats && this.eventFrame*this.repeats>=this.duration*this.rep){
          const k=this.rep++, s=this.hit;
          this.voice.trigger(s.note,s.accent&&!k,s.slide&&!k,Math.trunc(this.duration*p.gate/(100*this.repeats)));
          this.voice.velocity=(s.accent?1:0.76)*(1-0.16*k);
        }
        this.eventFrame++;
        this.phase+=this.stride;
      }
      this.gain+=(target-this.gain)*0.008;
      let y=this.voice.sample()*(live?1:0);
      if(this.click>0.0001){
        const c=this.click, k=c*c*c;
        this.clickPhase+=(48+102*k*k)*6.283185307/this.rate;
        if(p.guide) y+=0.29*c*Math.sin(this.clickPhase);
        this.click*=1-15/this.rate;
      }
      out[i]=this.gain<0.00001?0:y*this.gain;
    }
  }
}
