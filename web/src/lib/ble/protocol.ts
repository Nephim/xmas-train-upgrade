export const ids = [
  "4fafc201-1fb5-459e-8fcc-c5c9c331914b",
  "beb5483e-36e1-4688-b7f5-ea07361b26a8",
  "1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e",
  "d8de624e-140f-4a22-8594-e2216b84a5f2",
  "a8985fda-51aa-4f19-a777-71cf52abba1e",
  "e9b2a104-6c3f-4d8a-9b12-3f7e5c8a1d40",
];
export type Profile = {
  accel: number;
  decel: number;
  curve: number;
  cap: number;
};
export type TrainSettings = {
  keepRunning: boolean;
  autoChug: boolean;
  departArrival: boolean;
  jukebox: boolean;
  autopilot: boolean;
  autopilotSpeed: number;
};
export const defaultSettings: TrainSettings = {
  keepRunning: false,
  autoChug: true,
  departArrival: false,
  jukebox: false,
  autopilot: false,
  autopilotSpeed: 45,
};
export const presets: Record<string, Profile> = {
  "Heavy Steam": { accel: 30, decel: 50, curve: 2, cap: 80 },
  Express: { accel: 75, decel: 80, curve: 1, cap: 100 },
  Instant: { accel: 100, decel: 100, curve: 0, cap: 100 },
};
export function control(speed: number, light: boolean, stop = false) {
  return Uint8Array.of(
    stop ? 0 : Math.round(Math.max(-100, Math.min(100, speed))),
    stop ? 2 : Number(light),
  );
}
export function encode(p: Profile) {
  return Uint8Array.of(p.accel, p.decel, p.curve, p.cap);
}
export function encodeSettings(s: TrainSettings) {
  const flags =
    (s.keepRunning ? 1 : 0) |
    (s.autoChug ? 2 : 0) |
    (s.departArrival ? 4 : 0) |
    (s.jukebox ? 8 : 0) |
    (s.autopilot ? 16 : 0);
  return Uint8Array.of(
    flags,
    Math.round(Math.max(20, Math.min(80, s.autopilotSpeed || 45))),
    0,
    0,
  );
}
export function decodeSettings(d: DataView): TrainSettings {
  if (d.byteLength < 2) return { ...defaultSettings };
  const f = d.getUint8(0);
  return {
    keepRunning: !!(f & 1),
    autoChug: !!(f & 2),
    departArrival: !!(f & 4),
    jukebox: !!(f & 8),
    autopilot: !!(f & 16),
    autopilotSpeed: d.getUint8(1) || 45,
  };
}
export function decode(d: DataView) {
  if (d.byteLength < 6) throw Error("Unexpected telemetry length");
  const flags = d.getUint8(5);
  return {
    speed: d.getInt8(0),
    battery: d.getUint8(1),
    mv: d.getUint16(2, true),
    lamp: d.getUint8(4),
    audio: !!(flags & 1),
    awake: !!(flags & 2),
    fault: !!(flags & 4),
    locked: !!(flags & 8),
    autopilot: !!(flags & 16),
    jukebox: !!(flags & 32),
    keepRunning: !!(flags & 64),
    song: d.byteLength >= 7 ? d.getUint8(6) : 0,
  };
}
