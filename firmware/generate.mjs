// Original mono PCM effects & public-domain Christmas melodies (16 kHz 16-bit).
// Repeatable noise makes regenerated WAVs identical.
import { mkdirSync, writeFileSync } from "node:fs";
mkdirSync(new URL("./data/", import.meta.url), { recursive: true });
let seed = 123;
const sin = (f, t) => Math.sin(2 * Math.PI * f * t);

function clip(name, duration, sample) {
  const n = Math.round(duration * 16000),
    b = Buffer.alloc(44 + 2 * n);
  b.write("RIFF");
  b.writeUInt32LE(b.length - 8, 4);
  b.write("WAVEfmt ", 8);
  b.writeUInt32LE(16, 16);
  b.writeUInt16LE(1, 20);
  b.writeUInt16LE(1, 22);
  b.writeUInt32LE(16000, 24);
  b.writeUInt32LE(32000, 28);
  b.writeUInt16LE(2, 32);
  b.writeUInt16LE(16, 34);
  b.write("data", 36);
  b.writeUInt32LE(2 * n, 40);
  for (let i = 0; i < n; i++) {
    const t = i / 16000;
    const env = Math.min(1, t * 120, (duration - t) * 60);
    const v = Math.max(-1, Math.min(1, sample(t) * env));
    b.writeInt16LE(Math.round(24000 * v), 44 + i * 2);
  }
  writeFileSync(new URL("./data/" + name + ".wav", import.meta.url), b);
}

// MIDI note number to Hz (60 = C4, 69 = A4 = 440 Hz)
const hz = (midi) => 440 * 2 ** ((midi - 69) / 12);

// Warm music-box / glockenspiel voice for melodies, soft triangle-like voice for bass.
function renderSong(name, bpm, melody, bass = []) {
  const beatSec = 60 / bpm;
  const expand = (seq) => {
    let t = 0;
    return seq.map(([note, beats]) => {
      const ev = { note, start: t, dur: beats * beatSec };
      t += beats * beatSec;
      return ev;
    });
  };
  const mEv = expand(melody);
  const bEv = expand(bass);
  const total = Math.max(
    mEv.length ? mEv[mEv.length - 1].start + mEv[mEv.length - 1].dur : 0,
    bEv.length ? bEv[bEv.length - 1].start + bEv[bEv.length - 1].dur : 0,
  );
  const n = Math.round(total * 16000);
  const buf = new Float32Array(n);

  for (const ev of mEv) {
    if (!ev.note) continue;
    const f = hz(ev.note);
    const i0 = Math.floor(ev.start * 16000);
    const i1 = Math.min(n, Math.floor((ev.start + ev.dur + 0.14) * 16000));
    for (let i = i0; i < i1; i++) {
      const u = i / 16000 - ev.start;
      const env =
        Math.min(1, u * 160) *
        Math.exp(-1.5 * u) *
        (u > ev.dur ? Math.max(0, 1 - (u - ev.dur) / 0.14) : 1);
      buf[i] +=
        0.65 *
        env *
        (sin(f, u) + 0.45 * sin(2 * f, u) + 0.2 * sin(3 * f, u));
    }
  }
  for (const ev of bEv) {
    if (!ev.note) continue;
    const f = hz(ev.note);
    const i0 = Math.floor(ev.start * 16000);
    const i1 = Math.min(n, Math.floor((ev.start + ev.dur) * 16000));
    for (let i = i0; i < i1; i++) {
      const u = i / 16000 - ev.start;
      const env = Math.min(1, u * 80) * Math.exp(-1.1 * u);
      buf[i] += 0.35 * env * (sin(f, u) + 0.3 * sin(2 * f, u));
    }
  }

  let peak = 0.001;
  for (let i = 0; i < n; i++) peak = Math.max(peak, Math.abs(buf[i]));
  // Gentle soft-clip compression boosts average loudness above the fixed
  // DRV8833 analog floor (higher SNR like compressed pop MP3s).
  const drive = 1.9 / peak;
  const norm = 0.96 / Math.tanh(1.9);
  clip(name, total, (t) => {
    const idx = Math.min(n - 1, Math.floor(t * 16000));
    return Math.tanh(buf[idx] * drive) * norm;
  });
}

// 1. Steam whistle
clip(
  "whistle",
  1.25,
  (t) =>
    0.48 *
    (sin(580, t) + 0.7 * sin(730, t) + 0.4 * sin(877, t)) *
    (0.85 + 0.14 * sin(5, t)),
);

// 2. Locomotive brass bell
clip(
  "bell",
  1.5,
  (t) =>
    0.55 *
    Math.exp(-3 * t) *
    (sin(994, t) + 0.6 * sin(1503, t) + 0.35 * sin(2312, t)),
);

// 3. Speed-modulated steam chug
let noise = 0;
clip("chug", 0.4, (t) => {
  seed = (seed * 16807) % 2147483647;
  noise = 0.8 * noise + 0.2 * (seed / 1073741824 - 1);
  return 0.55 * (noise * 3 + 0.4 * sin(100, t)) * Math.exp(-14 * t);
});

// 4. Jingle Bells (chorus, C major, 160 BPM)
renderSong(
  "jingle",
  160,
  [
    [76, 1], [76, 1], [76, 2],
    [76, 1], [76, 1], [76, 2],
    [76, 1], [79, 1], [72, 1.5], [74, 0.5],
    [76, 4],
    [77, 1], [77, 1], [77, 1.5], [77, 0.5],
    [77, 1], [76, 1], [76, 1], [76, 0.5], [76, 0.5],
    [76, 1], [74, 1], [74, 1], [76, 1],
    [74, 2], [79, 2],
    [76, 1], [76, 1], [76, 2],
    [76, 1], [76, 1], [76, 2],
    [76, 1], [79, 1], [72, 1.5], [74, 0.5],
    [76, 4],
    [77, 1], [77, 1], [77, 1.5], [77, 0.5],
    [77, 1], [76, 1], [76, 1], [76, 0.5], [76, 0.5],
    [79, 1], [79, 1], [77, 1], [74, 1],
    [72, 4],
  ],
  [
    [60, 2], [67, 2], [60, 2], [67, 2], [60, 2], [67, 2], [60, 2], [64, 2],
    [65, 2], [60, 2], [60, 2], [64, 2], [62, 2], [62, 2], [67, 2], [67, 2],
    [60, 2], [67, 2], [60, 2], [67, 2], [60, 2], [67, 2], [60, 2], [64, 2],
    [65, 2], [60, 2], [60, 2], [64, 2], [67, 2], [67, 2], [60, 4],
  ],
);

// 5. We Wish You a Merry Christmas (G major, 150 BPM, 3/4)
renderSong(
  "merry",
  150,
  [
    [62, 1],
    [67, 1], [67, 0.5], [69, 0.5], [67, 0.5], [66, 0.5],
    [64, 1], [64, 1], [64, 1],
    [69, 1], [69, 0.5], [71, 0.5], [69, 0.5], [67, 0.5],
    [66, 1], [62, 1], [62, 1],
    [71, 1], [71, 0.5], [72, 0.5], [71, 0.5], [69, 0.5],
    [67, 1], [64, 1], [62, 0.5], [62, 0.5],
    [64, 1], [69, 1], [66, 1],
    [67, 2], [0, 1],
  ],
  [
    [0, 1],
    [55, 3], [60, 3], [57, 3], [50, 3],
    [59, 3], [60, 3], [57, 1.5], [50, 1.5],
    [55, 3],
  ],
);

// 6. Silent Night (C major, 108 BPM, 3/4)
renderSong(
  "silent",
  108,
  [
    [67, 1.5], [69, 0.5], [67, 1], [64, 3],
    [67, 1.5], [69, 0.5], [67, 1], [64, 3],
    [74, 2], [74, 1], [71, 3],
    [72, 2], [72, 1], [67, 3],
    [69, 2], [69, 1], [72, 1.5], [71, 0.5], [69, 1],
    [67, 1.5], [69, 0.5], [67, 1], [64, 3],
  ],
  [
    [60, 3], [60, 3], [60, 3], [60, 3],
    [55, 3], [55, 3], [60, 3], [60, 3],
    [53, 3], [53, 3], [60, 3], [60, 3],
  ],
);

// 7. Deck the Halls (F major, 155 BPM, 4/4)
renderSong(
  "deck",
  155,
  [
    [72, 1.5], [70, 0.5], [69, 1], [67, 1],
    [65, 1], [67, 1], [69, 1], [65, 1],
    [67, 0.5], [69, 0.5], [70, 0.5], [67, 0.5], [69, 1.5], [67, 0.5],
    [65, 1], [64, 1], [65, 2],
    [72, 1.5], [70, 0.5], [69, 1], [67, 1],
    [65, 1], [67, 1], [69, 1], [65, 1],
    [67, 0.5], [69, 0.5], [70, 0.5], [67, 0.5], [69, 1.5], [67, 0.5],
    [65, 1], [64, 1], [65, 2],
  ],
  [
    [53, 2], [57, 2], [53, 2], [57, 2], [58, 2], [53, 2], [60, 2], [53, 2],
    [53, 2], [57, 2], [53, 2], [57, 2], [58, 2], [53, 2], [60, 2], [53, 2],
  ],
);
