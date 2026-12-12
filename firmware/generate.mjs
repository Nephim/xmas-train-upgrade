// Original mono PCM effects. Repeatable noise makes regenerated WAVs identical.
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
    let t = i / 16000;
    b.writeInt16LE(
      Math.round(13000 * Math.min(1, t * 120, (duration - t) * 60) * sample(t)),
      44 + i * 2,
    );
  }
  writeFileSync(new URL("./data/" + name + ".wav", import.meta.url), b);
}
clip(
  "whistle",
  1.25,
  (t) =>
    (sin(580, t) + 0.7 * sin(730, t) + 0.4 * sin(877, t)) *
    (0.85 + 0.14 * sin(5, t)),
);
clip(
  "bell",
  1.5,
  (t) =>
    Math.exp(-3 * t) * (sin(994, t) + 0.6 * sin(1503, t) + 0.35 * sin(2312, t)),
);
let noise = 0;
clip("chug", 0.4, (t) => {
  seed = (seed * 16807) % 2147483647;
  noise = 0.8 * noise + 0.2 * (seed / 1073741824 - 1);
  return (noise * 3 + 0.4 * sin(100, t)) * Math.exp(-14 * t);
});
let notes = [
  784, 659, 523, 659, 784, 1047, 988, 784, 880, 698, 587, 698, 784, 659, 523,
  523,
];
clip("jingle", 4, (t) => {
  let u = t % 0.25,
    f = notes[Math.floor(t * 4)];
  return (
    Math.min(1, u * 300) * Math.exp(-12 * u) * (sin(f, u) + 0.5 * sin(2 * f, u))
  );
});
