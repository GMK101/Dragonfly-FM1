// Browser equivalent of src/voice.h. No allocations in the audio loop.
class FluxVoice {
  constructor(sampleRate) {
    this.dt = 1 / sampleRate;
    this.hz = [32.703196,34.647829,36.708096,38.890873,41.203445,43.653529,
               46.249303,48.999429,51.913087,55,58.270470,61.735413];
    this.step = this.pitch = this.phase = this.aux = this.side = 0;
    this.polarity = 1;
    this.level = this.envelope = this.pluck = this.velocity = 0;
    this.color = this.damp = this.gain = 0;
    this.a1 = this.a2 = this.a3 = this.bp = this.lp = 0;
    this.gate = this.tick = this.shape = 0;
    this.tone(45, 50, 52, 38);
  }
  tone(cutoff, resonance, decay, drive) {
    const c = cutoff * 0.01, r = resonance * 0.01, d = decay * 0.01;
    this.colorGoal = c * c;
    this.dampGoal = 0.13 + 1.29 * (1 - r) * (1 - 0.5 * r);
    this.gainGoal = 1 + drive * 0.027;
    this.decayRate = this.dt / (0.015 + 0.36 * d * d);
  }
  trigger(midi, accent, slide, gateFrames) {
    const n = midi < 24 ? 0 : midi > 72 ? 48 : midi - 24;
    this.pitch = this.hz[n % 12] * (1 << Math.floor(n / 12)) * this.dt;
    if (!slide || this.step === 0) this.step = this.pitch;
    if (this.level === 0) {
      this.phase = 0.25;
      this.aux = 0.125;
      this.side = 0.375;
      this.polarity = 1;
      this.color = this.colorGoal;
      this.damp = this.dampGoal;
      this.gain = this.gainGoal;
    }
    this.gate = Math.max(0, Math.floor(gateFrames));
    this.velocity = accent ? 1 : 0.76;
    this.envelope = 1;
    if (slide && this.level > 0.08 && !accent)
      this.pluck += (1 - this.pluck) * 0.28;
    else
      this.pluck = accent ? 1.32 : 1;
    this.tick = 0;
  }
  advanceAux(step) {
    const p = this.aux;
    this.aux += step;
    if (this.aux >= 1) this.aux -= 1;
    return p;
  }
  advanceSide(step) {
    const p = this.side;
    this.side += step;
    if (this.side >= 1) this.side -= 1;
    return p;
  }
  roundWave(p) {
    p -= Math.trunc(p);
    const t = p < 0.5 ? 2*p : 2*p-2;
    const y = -4*t*(1-Math.abs(t));
    return y*(0.775+0.225*Math.abs(y));
  }
  blepSaw(p, step) {
    let saw = 2*p-1;
    if (p < step) {
      const t = 1-p/step;
      saw += t*t;
    } else if (p > 1-step) {
      const t = 1+(p-1)/step;
      saw -= t*t;
    }
    return saw;
  }
  character(p, saw) {
    const step=this.step, pluck=this.pluck;
    let a, b, sub;
    switch (this.shape) {
      case 6: // Bell
        a=this.advanceAux(step*2.714);
        return 0.52*this.roundWave(p)+0.31*this.envelope*this.roundWave(a)
             + 0.16*pluck*this.roundWave(2*a);
      case 7: // String pluck
        return 0.47*saw+0.25*this.roundWave(p)
             + pluck*(0.27*this.roundWave(3*p)+0.13*this.roundWave(5*p));
      case 8: // Organ
        return 0.49*this.roundWave(p)+0.25*this.roundWave(2*p)
             + 0.16*this.roundWave(3*p)+0.11*this.roundWave(4*p);
      case 9: // PWM
        a=this.advanceAux(0.73*this.dt);
        b=p+0.26+0.15*pluck+0.08*this.roundWave(a);
        if (b>=1) b-=1;
        return 0.57*(saw-this.blepSaw(b,step))+0.15*this.roundWave(p);
      case 10: // Detuned strings
      case 12: // Hoover
        a=step*(this.shape===10 ? 1.0065 : 1.025+0.095*pluck);
        b=step*(this.shape===10 ? 0.9930 : 0.986+0.071*pluck);
        a=this.blepSaw(this.advanceAux(a),a);
        b=this.blepSaw(this.advanceSide(b),b);
        return 0.40*saw+0.29*(a+b)+(this.shape===12 ? 0.21*this.polarity*(2*p-1) : 0);
      case 11: // Warm pad
        a=this.advanceAux(step*0.9966);
        b=step*1.004;
        return 0.46*this.roundWave(p)+0.32*this.roundWave(a)+0.22*this.blepSaw(this.advanceSide(b),b);
      case 13: // Reed
        return 0.48*this.roundWave(p)+0.27*this.roundWave(3*p)
             + 0.15*this.roundWave(5*p)+0.10*saw;
      case 14: // Sub
      case 15: // Rumble
        sub=this.polarity*(2*p-1);
        sub*=1.5-0.5*sub*sub;
        if (this.shape===14) return 0.65*sub+0.35*this.roundWave(p);
        a=this.advanceAux(step*(0.495+0.26*pluck));
        return 0.42*sub+0.30*this.roundWave(a)+0.32*saw;
      case 16: // Brass
        a=step*1.0065;
        return 0.51*saw+0.22*this.blepSaw(this.advanceAux(a),a)
             + 0.20*this.roundWave(p)+0.12*this.roundWave(2*p);
      default: // 17, hollow choir
        a=this.advanceAux(step*2.985);
        b=this.advanceSide(step*3.015);
        return 0.50*this.roundWave(p)+0.19*(this.roundWave(a)+this.roundWave(b))
             + 0.12*this.roundWave(5*p);
    }
  }
  sample() {
    if (!this.gate && this.level < 0.00001) {
      this.level = this.lp = this.bp = 0;
      return 0;
    }
    this.step += (this.pitch - this.step) * (74 * this.dt);
    const p = this.phase;
    let saw = 2 * p - 1;
    let t = p < 0.5 ? 2 * p : 2 * p - 2;
    let osc = 0.21 * saw * this.polarity - 1.12 * t * (1 - Math.abs(t));
    saw=this.blepSaw(p,this.step);
    if(this.shape>=6) osc=this.character(p,saw);
    else if(this.shape===1 || this.shape===2){
      const extra=this.blepSaw((p+0.5)%1,this.step);
      if(this.shape===1) osc+=0.38*(saw-extra);
      else osc=0.54*saw+0.44*(saw+extra);
    } else if(this.shape===3) osc*=1.65;
    else if(this.shape===4) osc=0.62*saw+0.30*this.polarity;
    else if(this.shape===5) osc=0.86*saw;
    else osc+=0.68*saw;
    this.phase += this.step;
    if (this.phase >= 1) {
      this.phase -= 1;
      this.polarity = -this.polarity;
    }
    if (this.tick === 0) {
      this.color += 0.075 * (this.colorGoal - this.color);
      this.damp += 0.075 * (this.dampGoal - this.damp);
      this.gain += 0.075 * (this.gainGoal - this.gain);
      const x = 3.14159265 * (0.72 * this.step + this.dt * (58 + 1750 * this.color
        + (180 + 3900 * this.color) * this.pluck));
      const x2 = x * x;
      const g = x * (1 + x2 * (0.33333333 + x2 * 0.16));
      this.a1 = 1 / (1 + g * (g + this.damp));
      this.a2 = g * this.a1;
      this.a3 = g * this.a2;
    }
    this.tick = (this.tick + 1) & 15;
    const delta = osc - this.lp;
    const band = this.a1 * this.bp + this.a2 * delta;
    const low = this.lp + this.a2 * this.bp + this.a3 * delta;
    this.bp = 2 * band - this.bp;
    this.lp = 2 * low - this.lp;
    const target = this.gate ? this.velocity * (0.16 + 0.84 * this.envelope) : 0;
    const attack=(this.shape===11 || this.shape===17) ? 70 :
                 (this.shape===10 || this.shape===16) ? 190 : 830;
    this.level += (target - this.level) * (this.gate ? attack : 180) * this.dt;
    if (this.gate) --this.gate;
    this.envelope *= 1 - 0.48 * this.decayRate;
    this.pluck *= 1 - this.decayRate;
    const y = this.gain * low;
    return 0.68 * this.level * (y >= 1.5 ? 1 : y <= -1.5 ? -1 : y * (1 - 0.148148148 * y * y));
  }
}
