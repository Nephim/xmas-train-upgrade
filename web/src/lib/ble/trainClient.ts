import { get, writable } from "svelte/store";
import {
  control,
  decode,
  decodeSettings,
  defaultSettings,
  encode,
  encodeSettings,
  ids,
  presets,
  type Profile,
  type TrainSettings,
} from "./protocol";

const PREFS_KEY = "xmasTrainPrefsV1";
type SavedPrefs = {
  volume: number;
  profile: Profile;
  settings: Omit<TrainSettings, "autopilot">;
  repeatMode: boolean;
  wakeLock: boolean;
};

function loadPrefs(): Partial<SavedPrefs> {
  try {
    const raw = localStorage.getItem(PREFS_KEY);
    return raw ? JSON.parse(raw) : {};
  } catch {
    return {};
  }
}

const saved = loadPrefs();
const empty = () => decode(new DataView(new ArrayBuffer(6)));

export const telemetry = writable(empty()),
  profile = writable<Profile>(saved.profile ?? presets["Heavy Steam"]),
  settings = writable<TrainSettings>({
    ...defaultSettings,
    ...(saved.settings ?? {}),
    autopilot: false, // never auto-start autopilot from localStorage
  }),
  volume = writable<number>(saved.volume ?? 70),
  repeatMode = writable<boolean>(saved.repeatMode ?? true),
  wakeLockPref = writable<boolean>(saved.wakeLock ?? true),
  whistleBurst = writable<number>(0);

export const connectionState = writable<"Offline" | "Connecting" | "Connected">(
  "Offline",
);
export const notice = writable(""),
  target = writable(0), // NEVER stored or restored in localStorage
  lamp = writable(false),
  musicLoop = writable(0);

function savePrefs() {
  try {
    const s = get(settings);
    const data: SavedPrefs = {
      volume: get(volume),
      profile: get(profile),
      settings: {
        keepRunning: s.keepRunning,
        autoChug: s.autoChug,
        departArrival: s.departArrival,
        jukebox: s.jukebox,
        autopilotSpeed: s.autopilotSpeed,
      },
      repeatMode: get(repeatMode),
      wakeLock: get(wakeLockPref),
    };
    localStorage.setItem(PREFS_KEY, JSON.stringify(data));
  } catch {}
}

volume.subscribe(savePrefs);
profile.subscribe(savePrefs);
settings.subscribe(savePrefs);
repeatMode.subscribe(savePrefs);
wakeLockPref.subscribe(() => {
  savePrefs();
  syncWakeLock();
});

// Screen Wake Lock API (keeps phone awake when connected & enabled)
let wakeSentinel: WakeLockSentinel | null = null;
async function syncWakeLock() {
  const want =
    get(connectionState) === "Connected" &&
    get(wakeLockPref) &&
    !document.hidden;
  if (want && !wakeSentinel && "wakeLock" in navigator) {
    try {
      wakeSentinel = await navigator.wakeLock.request("screen");
      wakeSentinel.addEventListener("release", () => {
        wakeSentinel = null;
      });
    } catch {}
  } else if (!want && wakeSentinel) {
    try {
      await wakeSentinel.release();
    } catch {}
    wakeSentinel = null;
  }
}

type Job = { index: number; bytes: Uint8Array<ArrayBuffer> };
let device: BluetoothDevice | undefined,
  chars: (BluetoothRemoteGATTCharacteristic | undefined)[] = [];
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
  musicLoop.set(0);
  settings.update((s) => ({ ...s, autopilot: false }));
  syncWakeLock();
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
    musicLoop.set(0);
    jobs = [];
    dirty = !t.fault;
  }
  const cur = get(settings);
  if (cur.autopilot !== t.autopilot || cur.jukebox !== t.jukebox) {
    settings.set({ ...cur, autopilot: t.autopilot, jukebox: t.jukebox });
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
    const list: (BluetoothRemoteGATTCharacteristic | undefined)[] = [];
    for (const uuid of ids.slice(1, 5))
      list.push(await service.getCharacteristic(uuid));
    // Optional 5th characteristic (Settings) for backward compatibility.
    try {
      list.push(await service.getCharacteristic(ids[5]));
    } catch {
      list.push(undefined);
    }
    const p = await list[1]!.readValue();
    const trainProfile: Profile = {
      accel: p.getUint8(0),
      decel: p.getUint8(1),
      curve: p.getUint8(2),
      cap: p.getUint8(3),
    };
    const initial = await list[3]!.readValue();
    const initialTelemetry = decode(initial);
    let trainSettings: TrainSettings | undefined;
    if (list[4]) {
      try {
        trainSettings = decodeSettings(await list[4].readValue());
      } catch {}
    }
    if (id !== session) return;
    chars = list;
    update(initial);
    list[3]!.addEventListener("characteristicvaluechanged", receive);
    await list[3]!.startNotifications();
    if (id !== session) return;
    connectionState.set("Connected");
    syncWakeLock();

    // If train is already running (Autopilot or keepRunning), adopt its live state.
    if (initialTelemetry.autopilot || initialTelemetry.speed !== 0) {
      target.set(initialTelemetry.speed);
      profile.set(trainProfile);
      if (trainSettings) settings.set(trainSettings);
    } else {
      // Otherwise push saved local preferences (never throttle!).
      enqueue({ index: 1, bytes: encode(get(profile)) }, true);
      if (chars[4])
        enqueue({ index: 4, bytes: encodeSettings(get(settings)) }, true);
      enqueue({ index: 2, bytes: Uint8Array.of(0, 0, get(volume)) }, true);
    }
    last = -Infinity;
    dirty = true;
    pump();
  } catch (e) {
    if (id === session) fail(e);
  }
}
export function throttle(value: number) {
  const cap = get(profile).cap;
  const clamped = Math.max(-cap, Math.min(cap, Math.round(value)));
  if (clamped !== 0 && get(settings).autopilot) {
    settings.update((s) => ({ ...s, autopilot: false }));
  }
  target.set(clamped);
  dirty = true;
  pump();
}
export function stepThrottle(delta: number) {
  throttle(get(target) + delta);
}
export function toggleLamp() {
  lamp.update((x) => !x);
  dirty = true;
  pump();
}
export function stop() {
  target.set(0);
  lamp.set(false);
  musicLoop.set(0);
  if (get(settings).autopilot) {
    settings.update((s) => ({ ...s, autopilot: false }));
  }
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
  if (jobs.length >= 12) {
    notice.set("Command queue full");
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
export function updateSettings(patch: Partial<TrainSettings>) {
  const next = { ...get(settings), ...patch };
  settings.set(next);
  if (chars[4]) {
    enqueue({ index: 4, bytes: encodeSettings(next) }, true);
  }
  // If user just turned Jukebox ON while idle, start the playlist immediately.
  if (patch.jukebox && !get(telemetry).audio) {
    sound(2, 8);
  }
}
export function toggleAutopilot() {
  const on = !get(settings).autopilot;
  if (on) {
    updateSettings({ autopilot: true });
    whistleBurst.update((n) => n + 1);
  } else {
    musicLoop.set(0);
    updateSettings({ autopilot: false, jukebox: false });
    sound(4);
    target.set(0);
    dirty = true;
    pump();
  }
}
export function sound(command: number, id = 0) {
  if (command === 1 && id === 1) whistleBurst.update((n) => n + 1);
  if (command === 2 && id !== 3) musicLoop.set(id);
  else if (command === 3 && id !== 3) musicLoop.set(0);
  else if (command === 4) {
    musicLoop.set(0);
    if (get(settings).jukebox) updateSettings({ jukebox: false });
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
    fail(Error("Telemetry lost. Reconnect to resume."));
    return;
  }
  if (busy) return;
  let job: Job | undefined;
  const auto = get(settings).autopilot;
  if (
    urgent ||
    (!auto && !get(telemetry).fault && now - last >= (dirty ? 50 : 250))
  ) {
    job = { index: 0, bytes: control(get(target), get(lamp), urgent) };
    last = now;
    dirty = urgent;
    urgent = false;
  } else job = jobs.shift();
  if (!job) return;
  const c = chars[job.index];
  if (!c) return;
  busy = true;
  const id = session;
  try {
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
  syncWakeLock();
  if (document.hidden) {
    const s = get(settings);
    if (!s.keepRunning && !s.autopilot) stop();
  }
});
window.addEventListener("pagehide", () => {
  const s = get(settings);
  if (!s.keepRunning && !s.autopilot) disconnect();
});
