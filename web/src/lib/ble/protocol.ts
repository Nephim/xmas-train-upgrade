export const ids = [
  "4fafc201-1fb5-459e-8fcc-c5c9c331914b",
  "beb5483e-36e1-4688-b7f5-ea07361b26a8",
  "1c95d5e3-d8f7-413a-bf3d-7a2e5d7be87e",
  "d8de624e-140f-4a22-8594-e2216b84a5f2",
  "a8985fda-51aa-4f19-a777-71cf52abba1e",
];
export type Profile = {
  accel: number;
  decel: number;
  curve: number;
  cap: number;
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
export function decode(d: DataView) {
  if (d.byteLength !== 6) throw Error("Unexpected telemetry length");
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
  };
}
