// Browser studies at the FM-1 LCD's native pixel count. No audio or device I/O.
function dragonflyBody(c,x,y,scale,ink,shine,background,cell,selected=-1) {
  c.save();
  c.translate(x,y); c.scale(scale,scale);
  function polygon(points,fill,stroke,width=1) {
    c.beginPath();
    points.forEach(([a,b],i)=>i?c.lineTo(a,b):c.moveTo(a,b));
    c.closePath();
    if(fill){c.fillStyle=fill;c.fill()}
    if(stroke){c.lineWidth=width;c.strokeStyle=stroke;c.stroke()}
  }
  function ellipse(u,v,w,h,colour){
    c.beginPath();c.ellipse(u,v,w,h,0,0,Math.PI*2);c.fillStyle=colour;c.fill();
  }
  // The four cells in each wing run from the thorax to the tip.
  const front=[[[7,-6],[8,-1]],[[29,-21],[34,-5]],[[51,-31],[59,-12]],[[75,-41],[84,-22]],[[94,-45],[102,-34]]];
  const rear=[[[9,2],[7,7]],[[34,0],[23,19]],[[54,4],[43,27]],[[74,11],[67,33]],[[90,20],[86,34]]];
  const mix=(a,b,t)=>a.map((v,i)=>v*(1-t)+b[i]*t);
  for(let q=0;q<4;q++) {
    c.save();
    if(q===0||q===3)c.scale(-1,1);
    const top=q<2, p=top?front:rear;
    const tip=top?[[102,-45],[107,-42],[107,-39]]:[[95,25],[95,30],[92,33]];
    for(let j=0;j<4;j++){
      const i=q*4+j;
      const [a,b]=p[j],[d,e]=p[j+1];
      const pts=[a,d,...(j===3?tip:[]),e,b];
      polygon(pts,cell(i),background,1.8);
      c.globalAlpha=.42;
      polygon([a,d,e],null,background,.85);
      c.globalAlpha=1;
      if(selected===i)polygon(pts,null,shine,1.65);
    }
    const rim=p.map(s=>s[0]).concat(tip,p.map(s=>s[1]).reverse());
    polygon(rim,null,ink,1.2);
    const a=p[3][0],b=p[4][0];
    polygon([mix(a,b,.18),mix(a,b,.74),mix(b,p[4][1],.20),mix(a,p[3][1],.17)],shine);
    c.restore();
  }
  // Compound eyes, paired facets, thorax and articulated abdomen.
  for(const s of [-1,1]) {
    ellipse(s*4.3,-16,4.9,5.6,shine);
    ellipse(s*4.5,-15,2,2.5,ink);
    polygon([[s*1,-10],[s*5,-9],[s*7,1],[s*3,11],[s*1,11]],ink);
  }
  polygon([[-2,-20],[2,-20],[2,-9],[-2,-9]],ink);
  polygon([[-4,13],[4,13],[3,21],[-3,21]],shine);
  for(let i=0;i<7;i++){
    const w=3.1-.18*i,t=22+i*6.5;
    polygon([[-w,t],[w,t],[w-.4,t+5.2],[-w+.4,t+5.2]],i===6?shine:ink);
  }
  polygon([[-2,67],[2,67],[0,72]],shine);
  c.restore();
}

function dragonflyLCD(canvas,screen,v) {
  const c=canvas.getContext('2d');
  const {steps,pitch,mode,scale,bpm,sound,pattern,density,swing,evolve,length,step}=v;
  const pad=n=>String(n).padStart(2,'0');
  const on=i=>i<length&&steps[i].on;
  function box(x,y,w,h,colour){c.fillStyle=colour;c.fillRect(x,y,w,h)}
  function label(t,x,y,size,colour,align='left',width=220,font='Arial',weight='bold') {
    c.font=weight+' '+size+'px '+font;
    c.fillStyle=colour;c.textAlign=align;c.textBaseline='alphabetic';
    c.fillText(t,x,y,width);
  }
  function number(t,x,y,size,colour,align='left',width=220){
    label(t,x,y,size,colour,align,width,'Consolas, monospace');
  }
  function wordmark(x,y,colour){
    label('DRAGONFLY',x,y,17,colour,'left',106,'Arial','italic 900');
    label('by GMK',x+110,y,11,colour,'left',46);
  }
  const key=pitch+' '+mode;
  if(screen===0){
    const bg='#090c1d',cream='#f5f5ee',mint='#77f7e0',lime='#d2fb57',dim='#a4b1d0',rail='#2a3252',cursor='#ff8059';
    box(0,0,240,240,bg);
    wordmark(10,21,cream);
    number(bpm,204,21,17,lime,'right');label('BPM',230,20,10,lime,'right');
    box(10,29,220,1,rail);
    label(sound.toUpperCase(),10,47,14,mint,'left',119);
    label(key,230,47,14,cream,'right',96);
    // Four groups of four sixteenths, clockwise starting at the top left.
    dragonflyBody(c,120,112,.99,mint,cream,bg,
      i=>i===step?cursor:i>=length?'#121627':on(i)?steps[i].accent?lime:mint:rail,step);
    [0,1,2,3].forEach(i=>{
      const right=i===1||i===2, x=right?217:23,y=i<2?62:165;
      number(pad(i*4+1),x,y,11,Math.floor(step/4)===i?cursor:dim,'center');
    });
    label('STEP',10,185,11,dim);
    number(step<0?'--':pad(step+1),43,186,17,step<0?dim:cursor);
    number('/'+pad(length),64,185,13,dim);
    label(pattern,230,185,12,cream,'right',97);
    box(10,194,220,1,rail);
    for(const [i,t,value] of [[0,'DENSITY',density+'/16'],[1,'EVOLVE',evolve+'%'],[2,'SWING',swing+'%']]){
      const x=10+i*79;
      label(t,x,209,11,dim);number(value,x,231,21,i?cream:lime);
    }
  } else if(screen===1){
    const bg='#071518',pale='#e1f5ef',soft='#92b1b4',mint='#64ffc5',sky='#62ceff',cursor='#ffac58';
    box(0,0,240,240,bg);
    dragonflyBody(c,27,18,.17,mint,pale,bg,i=>i%4===3?sky:mint);
    label('DRAGONFLY',50,22,15,pale,'left',94,'Arial','italic 900');
    label('by GMK',152,22,11,soft,'left',41);number(bpm,231,22,17,mint,'right');
    box(9,32,222,1,'#284348');
    label(pattern,9,52,16,pale,'left',122);
    label(key,231,52,13,mint,'right',94);
    const dy=9, dx=13;
    for(let n=12;n>=0;n--){
      const y=61+(12-n)*dy, allowed=scale.includes(n)||n===12;
      if(allowed && (scale.length<10||n%2===0)){
        const names=['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
        number(names[(v.root+n)%12],20,y+8,10,n%12?soft:mint,'right');
      }
      for(let i=0;i<16;i++){
        const x=25+i*dx,hit=on(i)&&steps[i].note===v.tonic+n;
        const tint=allowed?(i%4?'#20393e':'#2b4d53'):'#102226';
        box(x,y,12,8,i>=length?'#0d1a1d':hit?steps[i].accent?mint:sky:i===step?'#89633a':tint);
        if(hit&&steps[i].accent)box(x+2,y+2,2,4,bg);
      }
    }
    for(let i=0;i<16;i++){
      const x=25+i*dx;
      if(i===step)box(x,180,12,4,cursor);
      else if(i%4===0)box(x,180,12,2,soft);
      if(i%4===0||i===step)number(pad(i+1),x+6,195,11,i===step?cursor:soft,'center');
    }
    box(9,200,222,1,'#284348');
    label(sound,9,224,15,pale,'left',120);
    label('DENS',174,223,11,soft,'right');number(density+'/16',231,225,17,mint,'right',53);
  } else {
    const bg='#f5edcf',ink='#171e1b',verm='#df4922',dark='#414537';
    box(0,0,240,240,bg);
    box(0,0,240,32,ink);
    wordmark(10,22,bg);
    label('LIVE',228,22,13,'#ff9a62','right');
    label('DENSITY',10,53,12,dark);
    label(key,229,53,14,ink,'right',114);
    label(pad(density),6,118,78,ink,'left',95,'Arial','900');
    number('/16',97,116,22,dark);
    dragonflyBody(c,184,84,.417,ink,verm,bg,i=>i===step?verm:ink);
    label(sound,10,141,15,ink,'left',121);
    label(pattern,230,141,12,dark,'right',97);
    for(let i=0;i<16;i++){
      const x=10+i*13+4*Math.floor(i/4), height=on(i)?steps[i].accent?28:20:5;
      if(i<length)box(x,181-height,11,height,i===step?verm:on(i)?ink:'#a7a592');
      if(i===step)box(x,183,11,6,verm);
      else if(i%4===0)box(x,184,11,3,ink);
    }
    box(10,193,220,2,ink);
    for(const [i,t,value] of [[0,'EVOLVE',evolve+'%'],[1,'SWING',swing+'%'],[2,'BPM',bpm]]){
      const x=10+79*i;
      label(t,x,209,11,dark);
      number(value,x,231,23,i===2?verm:ink);
    }
  }
}
