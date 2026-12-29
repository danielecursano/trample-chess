// Short sounds for the board, made in the browser so that there are no audio files to load.
'use strict';
let audio = null;

// Browsers keep a page silent until the first click, touch or key press.
for (const type of ['pointerdown', 'pointerup', 'keydown']) {
  addEventListener(type, () => {
    audio ??= new AudioContext();
    if (audio.state !== 'running') audio.resume().catch(() => {});
  });
}

// A wooden knock: a short burst of filtered noise over a low thump.
function knock(ctx, at, pitch, volume) {
  const length = 0.09;
  const noise = ctx.createBuffer(1, Math.ceil(ctx.sampleRate * length), ctx.sampleRate);
  const data = noise.getChannelData(0);
  for (let i = 0; i < data.length; i++) data[i] = (Math.random() * 2 - 1) * (1 - i / data.length) ** 6;
  const burst = new AudioBufferSourceNode(ctx, { buffer: noise });
  const filter = new BiquadFilterNode(ctx, { type: 'bandpass', frequency: pitch * 6, Q: 0.9 });
  burst
    .connect(filter)
    .connect(new GainNode(ctx, { gain: volume * 1.6 }))
    .connect(ctx.destination);
  burst.start(at);
  tone(ctx, at, pitch, length, volume);
}

function tone(ctx, at, pitch, length, volume) {
  const osc = new OscillatorNode(ctx, { type: 'sine', frequency: pitch });
  const gain = new GainNode(ctx, { gain: 0 });
  gain.gain.setValueAtTime(0, at);
  gain.gain.linearRampToValueAtTime(volume, at + 0.004);
  gain.gain.exponentialRampToValueAtTime(0.0001, at + length);
  osc.connect(gain).connect(ctx.destination);
  osc.start(at);
  osc.stop(at + length);
}

const SOUNDS = {
  move: (ctx, at) => knock(ctx, at, 190, 0.35),
  capture: (ctx, at) => {
    knock(ctx, at, 260, 0.45);
    knock(ctx, at + 0.055, 150, 0.4);
  },
  check: (ctx, at) => {
    knock(ctx, at, 190, 0.35);
    tone(ctx, at + 0.05, 740, 0.16, 0.16);
    tone(ctx, at + 0.15, 988, 0.24, 0.16);
  },
  checkmate: (ctx, at) => {
    knock(ctx, at, 150, 0.45);
    [523, 415, 330, 262].forEach((f, i) => tone(ctx, at + 0.08 + i * 0.14, f, i === 3 ? 0.9 : 0.35, 0.18));
  },
};

function sound(kind) {
  if (audio?.state === 'running') SOUNDS[kind](audio, audio.currentTime + 0.01);
}
