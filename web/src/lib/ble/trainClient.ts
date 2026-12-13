import { get, writable } from "svelte/store";
import {
  control,
  decode,
  encode,
  ids,
  presets,
  type Profile,
} from "./protocol";

const empty = () => decode(new DataView(new ArrayBuffer(6)));
export const telemetry = writable(empty()),
  profile = writable(presets["Heavy Steam"]),
  volume = writable(70);
export const connectionState = writable<"Offline" | "Connecting" | "Connected">(
  "Offline",
);
export const notice = writable(""),
  target = writable(0),
  lamp = writable(false),
  loop = writable(false),
  musicLoop = writable(0);
type Job = { index: number; bytes: Uint8Array<ArrayBuffer> };
let device: BluetoothDevice | undefined,
  chars: BluetoothRemoteGATTCharacteristic[] = [];
let busy = false,
  dirty = false,
  urgent = false,
  last = -Infinity,
  lastSeen = 0,
  session = 0;
let jobs: Job[] = [];

export function disconnect() {
  session++;
  const old = device;
  device = undefined;
  chars[3]?.removeEventListener("characteristicvaluechanged", receive);
  old?.removeEventListener("gattserverdisconnected", disconnect);
  old?.gatt?.disconnect();
  chars = [];
  jobs = [];
  dirty = urgent = busy = false;
  connectionState.set("Offline");
  telemetry.set(empty());
  target.set(0);
  lamp.set(false);
  loop.set(false);
  musicLoop.set(0);
}
function fail(err: unknown) {
  disconnect();
  notice.set(err instanceof Error ? err.message : String(err));
}
function update(value: DataView) {
  const t = decode(value);
  lastSeen = performance.now();
  if (t.fault || t.locked) {
    target.set(0);
    lamp.set(false);
    loop.set(false);
    musicLoop.set(0);
    jobs = [];
    dirty = !t.fault;
  }
  telemetry.set(t);
}
function receive(event: Event) {
  try {
    update((event.target as BluetoothRemoteGATTCharacteristic).value!);
  } catch (e) {
    fail(e);
  }
}
export async function connect() {
  if (!navigator.bluetooth) {
    notice.set(
      "Use HTTPS or localhost in a Web Bluetooth browser, such as Chrome on Android.",
    );
    return;
  }
  notice.set("");
  connectionState.set("Connecting");
  const id = ++session;
  try {
    const d = await navigator.bluetooth.requestDevice({
      filters: [{ services: [ids[0]] }],
    });
    if (id !== session) return;
    device = d;
    d.addEventListener("gattserverdisconnected", disconnect);
    const server = await d.gatt!.connect();
    const service = await server.getPrimaryService(ids[0]);
    const list = [];
    for (const uuid of ids.slice(1))
      list.push(await service.getCharacteristic(uuid));
    const p = await list[1].readValue();
    profile.set({
      accel: p.getUint8(0),
      decel: p.getUint8(1),
      curve: p.getUint8(2),
      cap: p.getUint8(3),
    });
    const initial = await list[3].readValue();
    if (id !== session) return;
    chars = list;
    update(initial);
    list[3].addEventListener("characteristicvaluechanged", receive);
    await list[3].startNotifications();
    if (id !== session) return;
    connectionState.set("Connected");
    last = -Infinity;
    dirty = true;
    pump();
  } catch (e) {
    if (id === session) fail(e);
  }
}
export function throttle(value: number) {
  target.set(value);
  dirty = true;
  pump();
}
export function toggleLamp() {
  lamp.update((x) => !x);
  dirty = true;
  pump();
}
export function stop() {
  target.set(0);
  lamp.set(false);
  loop.set(false);
  musicLoop.set(0);
  jobs = [];
  urgent = true;
  dirty = true;
  pump();
}
function enqueue(job: Job, replace = false) {
  if (replace)
    jobs = jobs.filter(
      (j) => j.index !== job.index || (job.index === 2 && j.bytes[0] !== 0),
    );
  if (jobs.length >= 10) {
    notice.set("Sound queue full");
    return;
  }
  jobs.push(job);
  pump();
}
export function changeProfile(p: Profile) {
  profile.set(p);
  throttle(Math.max(-p.cap, Math.min(p.cap, get(target))));
  enqueue({ index: 1, bytes: encode(p) }, true);
}
export function sound(command: number, id = 0) {
  if (command === 2) {
    if (id === 3) loop.set(true);
    else musicLoop.set(id);
  } else if (command === 3) {
    if (id === 3 || id === 0) loop.set(false);
    else musicLoop.set(0);
  } else if (command === 4) {
    loop.set(false);
    musicLoop.set(0);
  }
  enqueue(
    { index: 2, bytes: Uint8Array.of(command, id, get(volume)) },
    command === 0,
  );
}
// Only one GATT write in flight. STOP discards queued writes and bypasses pacing.
async function pump() {
  if (get(connectionState) !== "Connected") return;
  const now = performance.now();
  if (now - lastSeen > 2600) {
    fail(Error("Telemetry lost. Reconnect at zero."));
    return;
  }
  if (busy) return;
  let job: Job | undefined;
  if (urgent || (!get(telemetry).fault && now - last >= (dirty ? 50 : 250))) {
    job = { index: 0, bytes: control(get(target), get(lamp), urgent) };
    last = now;
    dirty = urgent;
    urgent = false;
  } else job = jobs.shift();
  if (!job) return;
  busy = true;
  const id = session;
  try {
    const c = chars[job.index];
    if (c.writeValueWithResponse) await c.writeValueWithResponse(job.bytes);
    else await c.writeValue(job.bytes);
  } catch (e) {
    if (id === session) fail(e);
  } finally {
    if (id === session) busy = false;
  }
}
setInterval(pump, 10);
document.addEventListener("visibilitychange", () => {
  if (document.hidden) stop();
});
window.addEventListener("pagehide", disconnect);
