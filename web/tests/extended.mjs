import test from "node:test";
import assert from "node:assert/strict";
import { History } from "../src/lib/ble/battery.ts";
import { readFileSync } from "node:fs";
import { queuePacket, decodeInfo, ids } from "../src/lib/ble/protocol.ts";

test("controller service and characteristics match NimBLE byte order", () => {
  const file = new URL("../../firmware/main/ble_server.cpp", import.meta.url);
  const source = readFileSync(file, "utf8");
  const definitions = source.matchAll(/BLE_UUID128_INIT\(([^)]+)\)/g);
  const actual = Array.from(definitions, ([, bytes]) =>
    Buffer.from(bytes.split(",").map(Number)).reverse().toString("hex"),
  );
  assert.deepEqual(actual, ids.map((uuid) => uuid.replaceAll("-", "")));
});
test("playlist is bounded and unique", () => {
  assert.deepEqual([...queuePacket([7, 5], 1)], [1, 2, 7, 5, 0, 0, 0, 0, 0, 0]);
  for (const ids of [[], [1], [4, 4], [12]])
    assert.throws(() => queuePacket(ids, 1));
});
test("status uses little endian seconds", () => {
  const d = new DataView(new ArrayBuffer(20));
  assert.throws(() => decodeInfo(d));
  d.setUint8(0, 1);
  d.setUint16(4, 900, true);
  assert.equal(decodeInfo(d).left, 900);
});
test("ignore load dips and require comparable rests for estimates", () => {
  const h = new History();
  for (let i = 0; i < 30; i++)
    h.record(i * 2000, { mv: 3100, battery: 0, speed: 20, audio: true });
  assert.equal(h.low, false);
  assert.equal(h.range(), "");
  const stable = new History();
  for (let i = 0; i <= 400; i++)
    stable.record(i * 2000, {
      mv: 4000 - i / 2,
      battery: 80 - Math.floor(i / 40),
      speed: 0,
      audio: false,
    });
  assert.ok(stable.range());
  stable.record(802000, { mv: 4100, battery: 90, speed: 0, audio: false });
  assert.equal(stable.range(), "");
});
