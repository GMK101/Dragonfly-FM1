// Mirror of src/pattern.h. Use copyParams() before changing any step.
const defaults = {root:5,scale:0,style:0,seed:307,density:8,evolve:0,swing:16,bpm:132,
    cutoff:45,resonance:50,decay:52,drive:38,drift:1,gate:60,length:16,direction:0,rate:1,octave:2,sound:0,
    groove:0,edit:Array.from({length:16},()=>({on:0,pitch:0,chance:0,ratchet:0,accent:0,lock:0}))};
function copyParams(p=defaults) { return {...p,edit:p.edit.map(e=>({...e}))}; }
const scales = [[0,2,3,5,7,8,10],[0,2,3,5,7,9,10],[0,1,3,5,7,8,10],
    [0,3,5,7,10],[0,2,3,5,7,8,11],[0,2,4,5,7,9,11],[0,1,2,3,4,5,6,7,8,9,10,11]];
function fluxSnap(scale,n) {
    let near=0;
    for (const x of scales[scale]) if (Math.abs(x-n)<Math.abs(near-n)) near=x;
    return 12-n < Math.abs(near-n) ? 12 : near;
}
const weights = [
    [180,8,32,66,15,26,58,15,149,61,22,16,50,13,46,55],
    [12,38,180,26,4,52,76,36,8,45,149,30,5,74,58,32],
    [180,50,16,63,35,47,19,60,149,23,53,57,14,48,22,64],
    [16,4,180,15,31,8,12,63,6,15,149,4,47,10,17,40],
    [180,21,49,64,13,19,75,15,149,28,60,26,8,70,35,19],
    [180,21,60,14,68,25,50,11,149,12,56,34,65,15,72,22]
];
function hash(x) {
    x=Math.imul(x^(x>>>16),0x7feb352d);
    x=Math.imul(x^(x>>>15),0x846ca68b);
    return (x^(x>>>16))>>>0;
}
function pattern(p, bar) {
    const mode=p.style, key=p.seed*131+mode*11003, tonic=12*(p.octave+1)+p.root;
    const scale=scales[p.scale===6?0:p.scale], size=scale.length, out=[], order=[];
    const rootWeight=[44,35,22,60,31,16][mode], accentWeight=[22,28,36,10,28,14][mode];
    const slideWeight=[15,22,45,6,11,20][mode], drift=p.drift;
    let degree=0;
    for(let i=0;i<16;i++) {
        const w=weights[mode][i], anchor=w>=149, weak=w<50, h=hash(key+i);
        const turn=hash(h^Math.imul(bar,0x9e3779b9));
        const mutate=!anchor && bar!==0 && turn%100<p.evolve;
        const r=mutate?hash(turn+41):h, lane=hash(r^0x76ea3b9d);
        const choice=(r>>>8)%100+(drift-1)*12, left=p.length-i;
        if(anchor) degree=0;
        else if(left===1 || left===2) degree=drift&&(key&1)?size-left:left;
        else if(choice<rootWeight) degree=0;
        else if(choice<rootWeight+20) degree=size===5?3:4;
        else if(choice<rootWeight+31) degree=size===5?1:2;
        else if(drift===2 && choice>90) degree=(r>>>16)%(size+1);
        else {
            degree+=(r&0x20000)?1:-1;
            if(degree<0) degree=1;
            if(degree>size) degree=size-1;
        }
        const accent=+(anchor||(r>>>19)%100<accentWeight);
        out.push({on:0,note:tonic+(degree===size?12:scale[degree]),accent,
            slide:+(!anchor&&(r>>>24)%100<slideWeight),gate:(mode===1?39:48)+(r>>>15)%42,
            chance:weak&&!accent&&lane%100<24?25*(1+(lane>>>12)%3):100,
            ratchet:weak&&(lane>>>8)%100<9?2:1,
            lock:drift===2&&!anchor&&(lane>>>20)%100<24?[-80,-40,40,80][lane&3]:0,
            rank:w+(anchor?0:r%64)});
        const cell=p.groove&&!mutate?fluxGrooves[p.groove][i]:0;
        if(cell){
            degree=(cell-1)&7;
            if(size===5)degree=[0,1,1,2,3,4,4,5][degree];
            const s=out[i];
            s.note=tonic+(degree===size?12:scale[degree]);
            s.accent=+(cell>8);
            s.chance=100;s.ratchet=1;
            if(mode!==2)s.slide=0;
            s.rank+=s.accent?512:256;
        }
        order.push(i);
    }
    order.sort((a,b)=>out[b].rank-out[a].rank);
    for(let i=0;i<p.density;i++) out[order[i]].on=1;
    out.forEach((s,i)=>{
        const e=p.edit[i];
        if(e.on) s.on=+(e.on===2);
        if(e.pitch) s.note=tonic+fluxSnap(p.scale,e.pitch-1);
        if(e.accent) s.accent=+(e.accent===2);
        if(e.chance) s.chance=e.chance;
        if(e.ratchet) s.ratchet=e.ratchet;
        if(e.lock) s.lock=e.lock===1?0:e.lock;
        if(!i||!s.on||!out[i-1].on||out[i-1].note===s.note) s.slide=0;
        if(s.slide) out[i-1].gate=110;
    });
    return out;
}
