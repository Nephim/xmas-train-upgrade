import test from "node:test";
import assert from "node:assert/strict";
import {
  control,
  decode,
  decodeSettings,
  encode,
  encodeSettings,
  presets,
} from "../src/lib/ble/protocol.ts";
test("reverse, limits and stop priority", () => {
  assert.deepEqual([...control(-100, true)], [156, 1]);
  assert.deepEqual([...control(125, false)], [100, 0]);
  assert.deepEqual([...control(90, true, true)], [0, 2]);
});
test("little endian mV and all flags", () => {
  assert.deepEqual(
    decode(new DataView(Uint8Array.of(240, 75, 160, 15, 255, 127, 8).buffer)),
    {
      speed: -16,
      battery: 75,
      mv: 4000,
      lamp: 255,
      audio: true,
      awake: true,
      fault: true,
      locked: true,
      autopilot: true,
      jukebox: true,
      keepRunning: true,
      song: 8,
    },
  );
  assert.throws(() => decode(new DataView(new ArrayBuffer(5))));
});
test("profile order", () =>
  assert.deepEqual([...encode(presets["Heavy Steam"])], [30, 50, 2, 80]));
test("settings round-trip", () => {
  const s = {
    keepRunning: true,
    autoChug: true,
    departArrival: false,
    jukebox: true,
    autopilot: true,
    autopilotSpeed: 50,
  };
  const bytes = encodeSettings(s);
  assert.deepEqual([...bytes], [1 | 2 | 8 | 16, 50, 0, 0]);
  assert.deepEqual(decodeSettings(new DataView(bytes.buffer)), s);
});
