// Standard MIDI file, format 0. Export one traversal with every enabled hit.
function midiFile(p) {
  const ppq = 480, tempo = Math.round(60000000 / p.bpm);
  const steps = pattern(p, 0), span = fluxSpan(p);
  const unit = [ppq / 2, ppq / 4, ppq / 8][p.rate];
  const delay = unit * Math.trunc(p.swing / 2) / 100;
  const tick = n => n * unit + (n & 1 ? delay : 0);
  const track = [];
  let previous = 0;
  function event(at, ...bytes) {
    let delta = at - previous;
    const vlq = [delta & 127];
    while ((delta >>>= 7)) vlq.unshift(128 | (delta & 127));
    track.push(...vlq, ...bytes);
    previous = at;
  }
  event(0, 0xff, 0x51, 3, tempo >>> 16, (tempo >>> 8) & 255, tempo & 255);
  event(0, 0xff, 0x58, 4, 4, 2, 24, 8);
  for (let n = 0; n < span; n++) {
    const s = steps[fluxOrder(p, n)];
    if (!s.on) continue;  // Chance only affects live playback.
    const start = tick(n), slice = (tick(n + 1) - start) / s.ratchet;
    for (let k = 0; k < s.ratchet; k++) {
      // Round absolute times so subdivision errors never accumulate.
      const on = Math.round(start + k * slice);
      const end = Math.round(start + (k + 1) * slice);
      const off = Math.round(start + (k + p.gate / 100) * slice);
      const velocity = Math.round(127 * (s.accent ? 1 : 0.76) * (1 - k * 0.16));
      event(on, 0x90, s.note, velocity);
      event(Math.min(end, Math.max(on + 1, off)), 0x80, s.note, 0);
    }
  }
  event(Math.round(tick(span)), 0xff, 0x2f, 0);
  const ascii = text => Array.from(text, c => c.charCodeAt(0));
  const len = track.length;
  return Uint8Array.from([
    ...ascii("MThd"), 0, 0, 0, 6, 0, 0, 0, 1, ppq >>> 8, ppq & 255,
    ...ascii("MTrk"), len >>> 24, (len >>> 16) & 255, (len >>> 8) & 255, len & 255,
    ...track
  ]);
}
