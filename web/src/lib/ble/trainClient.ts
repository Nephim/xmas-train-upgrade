import { decodeInfo, queuePacket } from "./protocol";
import { History } from "./battery";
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

export const firmwareVersion = writable("Legacy"),
  extended = writable(false),
  hasSettings = writable(false),
  hasSong = writable(false),
  info = writable<ReturnType<typeof decodeInfo> | null>(null),
  catalog = writable<number[]>([]),
  journey = writable([0, 0, 0, 0]),
  historyData = writable(new History()),
  age = writable(0),
  observing = writable(false),
  liveQueue = writable<number[]>([]),
  haptics = writable(false),
  day = writable(false);
let wakeSentinel: WakeLockSentinel | null = null;
let requesting = false;
volume.subscribe(savePrefs);
profile.subscribe(savePrefs);
settings.subscribe(savePrefs);
repeatMode.subscribe(savePrefs);
wakeLockPref.subscribe(() => {
  savePrefs();
  syncWakeLock();
});

// Screen Wake Lock API (keeps phone awake when connected & enabled)
async function syncWakeLock() {
  const want =
    get(connectionState) === "Connected" &&
    get(wakeLockPref) &&
    !document.hidden;
  if (want && !requesting && !wakeSentinel && "wakeLock" in navigator) {
    try {
      requesting = true;
      const lock = await navigator.wakeLock.request("screen");
      if (
        get(connectionState) !== "Connected" ||
        !get(wakeLockPref) ||
        document.hidden
      )
        await lock.release();
      else {
        wakeSentinel = lock;
        lock.addEventListener("release", () => {
          if (wakeSentinel === lock) wakeSentinel = null;
        });
      }
    } catch {
    } finally {
      requesting = false;
    }
  } else if (!want && wakeSentinel) {
    try {
      const lock = wakeSentinel;
      wakeSentinel = null;
      await lock.release();
    } catch {}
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

let lastInfo = 0,
  retryTimer = 0,
  coasting = false;
let pendingAuto: boolean | null = null;
function lost() {
  const d = device;
  disconnect();
  if (!d) return;
  notice.set("Connection lost. Trying again…");
  retryTimer = window.setTimeout(() => connect(d, 1), 1200);
}
export function disconnect() {
  clearTimeout(retryTimer);
  coasting = false;
  pendingAuto = null;
  firmwareVersion.set("Legacy");
  observing.set(false);
  extended.set(false);
  hasSettings.set(false);
  catalog.set([]);
  info.set(null);
  liveQueue.set([]);
  session++;
  const old = device;
  device = undefined;
  chars[3]?.removeEventListener("characteristicvaluechanged", receive);
  old?.removeEventListener("gattserverdisconnected", lost);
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
  hasSong.set(value.byteLength >= 7);
  historyData.update((h) => {
    h.record(lastSeen, t);
    return h;
  });
  if (t.fault || (t.locked && !t.speed)) observing.set(false);
  if (pendingAuto === t.autopilot || t.fault) pendingAuto = null;
  if (t.fault || t.locked) {
    target.set(0);
    lamp.set(false);
    if (t.fault) musicLoop.set(0);
    if (t.fault) jobs = [];
    dirty = !t.fault;
  }
  if (!t.autopilot && !t.keepRunning && !t.speed && !t.locked)
    observing.set(false);
  const cur = get(settings);
  if (
    pendingAuto === null &&
    (cur.autopilot !== t.autopilot || cur.jukebox !== t.jukebox)
  ) {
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
export async function connect(previous?: BluetoothDevice, attempt = 0) {
  clearTimeout(retryTimer);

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
    const d =
      previous ??
      (await navigator.bluetooth.requestDevice({
        filters: [{ services: [ids[0]] }],
      }));
    if (id !== session) return;
    device = d;
    if (!attempt) d.addEventListener("gattserverdisconnected", lost);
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
    if (list[4]) {
      try {
        const extra = [];
        for (const uuid of ids.slice(6, 10))
          extra.push(await service.getCharacteristic(uuid));
        const status = decodeInfo(await extra[0].readValue());
        const queue = await extra[1].readValue(),
          tracks = await extra[2].readValue(),
          trip = await extra[3].readValue();
        if (id !== session) return;
        info.set(status);
        lastInfo = performance.now();
        catalog.set(
          Array.from({ length: 8 }, (_, i) => tracks.getUint16(i * 2, true)),
        );
        journey.set(Array.from({ length: 4 }, (_, i) => trip.getUint8(i)));
        liveQueue.set(
          Array.from({ length: queue.getUint8(1) }, (_, i) =>
            queue.getUint8(i + 2),
          ),
        );
        list.push(...extra);
        try {
          const version = await service.getCharacteristic(ids[10]);
          const label = await version.readValue();
          if (id === session)
            firmwareVersion.set(new TextDecoder().decode(label));
        } catch {}
      } catch {}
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
    historyData.set(new History());
    extended.set(!!list[8]);
    hasSettings.set(!!list[4]);
    update(initial);
    list[3]!.addEventListener("characteristicvaluechanged", receive);
    await list[3]!.startNotifications();
    if (id !== session) return;

    if (attempt) d.addEventListener("gattserverdisconnected", lost);
    connectionState.set("Connected");
    syncWakeLock();

    // If train is already running (Autopilot or keepRunning), adopt its live state.
    if (
      initialTelemetry.autopilot ||
      initialTelemetry.speed !== 0 ||
      initialTelemetry.keepRunning ||
      initialTelemetry.audio ||
      previous
    ) {
      observing.set(
        initialTelemetry.keepRunning ||
          initialTelemetry.autopilot ||
          initialTelemetry.speed !== 0,
      );
      target.set(0);
      profile.set(trainProfile);
      if (trainSettings) settings.set(trainSettings);
      else
        settings.update((s) => ({
          ...s,
          keepRunning: initialTelemetry.keepRunning,
        }));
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
    if (id === session) {
      fail(e);
      if (previous && attempt < 3)
        retryTimer = window.setTimeout(
          () => connect(previous, attempt + 1),
          1500 * attempt,
        );
    }
  }
}
export function throttle(value: number) {
  if (get(telemetry).fault || get(telemetry).locked) return;
  observing.set(false);
  const cap = get(profile).cap;
  const clamped = Math.max(-cap, Math.min(cap, Math.round(value)));
  if (get(settings).autopilot || get(telemetry).autopilot) {
    pendingAuto = false;
    jobs = jobs.filter((j) => j.index !== 4);
    if (!clamped) {
      if (get(extended)) coasting = true;
      else {
        stop();
        return;
      }
    }
    settings.update((s) => ({ ...s, autopilot: false }));
  }
  if (clamped) coasting = false;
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
  observing.set(false);
  coasting = false;
  pendingAuto = false;
  target.set(0);
  lamp.set(false);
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
  if (
    !get(settings).autopilot &&
    !get(observing) &&
    Math.abs(get(target)) > p.cap
  )
    throttle(Math.max(-p.cap, Math.min(p.cap, get(target))));
  enqueue({ index: 1, bytes: encode(p) }, true);
}
export function updateSettings(patch: Partial<TrainSettings>) {
  const next = { ...get(settings), ...patch };
  settings.set(next);
  if (chars[4]) {
    const bytes = encodeSettings(next);
    if (get(extended) && patch.autopilot === undefined && pendingAuto !== true)
      bytes[0] |= 128;
    enqueue({ index: 4, bytes }, true);
  }
  // If user just turned Jukebox ON while idle, start the playlist immediately.
  if (
    patch.jukebox &&
    !(get(hasSong) ? get(telemetry).song : get(telemetry).audio)
  ) {
    sound(2, 8);
  }
}
export function toggleAutopilot() {
  if (!get(hasSettings) || get(telemetry).fault || get(telemetry).locked)
    return;
  const on = !get(settings).autopilot;
  pendingAuto = on;
  observing.set(false);
  target.set(0);
  if (on) {
    updateSettings({ autopilot: true });
    whistleBurst.update((n) => n + 1);
  } else {
    if (get(extended)) {
      throttle(0);
      return;
    }
    musicLoop.set(0);
    updateSettings({ autopilot: false, jukebox: false });
    sound(4);
    target.set(0);
    dirty = true;
    pump();
  }
}
export function sound(command: number, id = 0) {
  if (command <= 2 && id >= 4) liveQueue.set([]);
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
export function configureTrip(config: number[]) {
  journey.set(config);
  if (get(extended))
    enqueue({ index: 8, bytes: Uint8Array.from(config) }, true);
}
export function playQueue(tracks: number[], mode: number) {
  if (!get(extended)) return;
  enqueue({ index: 6, bytes: queuePacket(tracks, mode) }, true);
  liveQueue.set([...tracks]);
}
// Only one GATT write in flight. STOP discards queued writes and bypasses pacing.
async function pump() {
  if (get(connectionState) !== "Connected") return;
  const now = performance.now();
  age.set(Math.floor((now - lastSeen) / 100) / 10);
  if (!urgent && now - lastSeen > 2600) {
    lost();
    return;
  }
  if (busy) return;
  let job: Job | undefined;
  const auto = get(settings).autopilot;
  if (
    urgent ||
    coasting ||
    (!get(observing) &&
      !auto &&
      !get(telemetry).fault &&
      now - last >= (dirty ? 50 : 250))
  ) {
    job = {
      index: 0,
      bytes:
        coasting && !urgent
          ? Uint8Array.of(0, 4)
          : control(get(target), get(lamp), urgent),
    };
    last = now;
    dirty = urgent;
    urgent = coasting = false;
  } else job = jobs.shift();
  if (
    !job &&
    chars[5] &&
    now - lastInfo > 1000 &&
    (auto || get(observing) || now - last < 150)
  ) {
    const id = session;
    busy = true;
    lastInfo = now;
    try {
      const data = await chars[5].readValue();
      if (id === session) info.set(decodeInfo(data));
    } catch {
    } finally {
      if (id === session) busy = false;
    }
    return;
  }
  if (!job) return;
  const c = chars[job.index];
  if (!c) return;
  busy = true;
  const id = session;
  try {
    if (c.writeValueWithResponse) await c.writeValueWithResponse(job.bytes);
    else await c.writeValue(job.bytes);
  } catch (e) {
    if (id === session) {
      if (!device?.gatt?.connected && device?.gatt?.connected !== undefined)
        lost();
      else fail(e);
    }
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

if (import.meta.env.PROD && "serviceWorker" in navigator) {
  navigator.serviceWorker
    .register("/sw.js")
    .catch(() => notice.set("Offline storage unavailable."));
}
