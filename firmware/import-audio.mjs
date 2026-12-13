// Converts local MP3 files in firmware/audio-src/ into train-ready audio in
// firmware/data/:
//   - Short SFX (whistle): canonical 44-byte 16 kHz unsigned 8-bit mono WAV
//   - Full-length songs: 40 kbps mono 16 kHz MP3 (stream-decoded by minimp3)
import { execFileSync } from "node:child_process";
import { existsSync, readdirSync, readFileSync, statSync, unlinkSync } from "node:fs";
import { join, resolve } from "node:path";

const root = resolve(import.meta.dirname);
const srcDir = join(root, "audio-src");
const outDir = join(root, "data");

function findFfmpeg() {
  const candidates = [
    "ffmpeg",
    "C:\\Program Files\\ShareX\\ffmpeg.exe",
    "C:\\Program Files (x86)\\Youtube-DLG\\ffmpeg.exe",
  ];
  for (const bin of candidates) {
    try {
      execFileSync(bin, ["-version"], { stdio: "ignore" });
      return bin;
    } catch {}
  }
  throw new Error("ffmpeg not found on PATH or standard Windows locations.");
}

const ffmpeg = findFfmpeg();
const files = existsSync(srcDir) ? readdirSync(srcDir) : [];

// Remove any legacy trimmed WAVs for full-length MP3 tracks.
for (const old of ["banjomus.wav", "rudolf.wav", "driving.wav", "lastxmas.wav"]) {
  const p = join(outDir, old);
  if (existsSync(p)) unlinkSync(p);
}

const songFilter =
  "highpass=f=220,lowpass=f=6800,dynaudnorm=f=150:g=15:p=0.92";

const specs = [
  {
    match: /steam train whistle/i,
    out: "whistle.wav",
    type: "wav",
    duration: 2.8,
    filter:
      "silenceremove=start_periods=1:start_silence=0.05:start_threshold=-40dB,highpass=f=220,lowpass=f=6800,dynaudnorm=f=100:g=9:p=0.95,afade=t=in:st=0:d=0.04,afade=t=out:st=2.3:d=0.5",
  },
  { match: /banjomus/i, out: "banjomus.mp3", type: "mp3", filter: songFilter },
  { match: /rudolf/i, out: "rudolf.mp3", type: "mp3", filter: songFilter },
  { match: /driving home/i, out: "driving.mp3", type: "mp3", filter: songFilter },
  { match: /last christmas/i, out: "lastxmas.mp3", type: "mp3", filter: songFilter },
];

function verifyCanonicalWav(path) {
  const b = readFileSync(path);
  const ok =
    b.length > 44 &&
    b.subarray(0, 4).toString("ascii") === "RIFF" &&
    b.subarray(8, 16).toString("ascii") === "WAVEfmt " &&
    b.readUInt32LE(16) === 16 &&
    b.readUInt32LE(20) === 0x00010001 &&
    b.readUInt32LE(24) === 16000 &&
    b.readUInt16LE(34) === 16 &&
    b.subarray(36, 40).toString("ascii") === "data" &&
    b.readUInt32LE(40) > 0;
  if (!ok) throw new Error(`Non-canonical WAV header in ${path}`);
  const secs = (b.readUInt32LE(40) / 32000).toFixed(1);
  console.log(`OK  ${path} (${(b.length / 1024).toFixed(0)} KB, ${secs}s, 16kHz 16-bit WAV)`);
}

for (const s of specs) {
  const found = files.find((f) => s.match.test(f));
  if (!found) {
    console.log(`SKIP ${s.out} (no matching file in firmware/audio-src/)`);
    continue;
  }
  const inPath = join(srcDir, found);
  const outPath = join(outDir, s.out);
  const args = ["-y", "-hide_banner", "-loglevel", "error"];
  if (s.duration) args.push("-t", String(s.duration));
  args.push("-i", inPath, "-af", s.filter, "-ac", "1", "-ar", "16000");
  if (s.type === "wav") {
    args.push(
      "-c:a", "pcm_s16le",
      "-map_metadata", "-1",
      "-fflags", "+bitexact",
      "-flags:a", "+bitexact",
      outPath,
    );
  } else {
    args.push(
      "-c:a", "libmp3lame",
      "-b:a", "32k",
      "-map_metadata", "-1",
      "-id3v2_version", "0",
      "-write_xing", "0",
      outPath,
    );
  }
  execFileSync(ffmpeg, args, { stdio: "inherit" });
  if (s.type === "wav") {
    verifyCanonicalWav(outPath);
  } else {
    const kb = (statSync(outPath).size / 1024).toFixed(0);
    console.log(`OK  ${outPath} (${kb} KB, 40kbps 16kHz mono MP3)`);
  }
}
