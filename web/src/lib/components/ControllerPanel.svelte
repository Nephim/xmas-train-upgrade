<script lang="ts">
  import Library from "./Library.svelte";
  import { clock } from "../ble/protocol";
  import {
    firmwareVersion,
    age,
    day,
    hasSettings,
    extended,
    journey,
    configureTrip,
    haptics,
    historyData,
    info,
    observing,
    hasSong,
    catalog,
  } from "../ble/trainClient";
  import TrainCanvas from "./TrainCanvas.svelte";
  import { presets } from "../ble/protocol";
  import {
    connectionState,
    connect,
    disconnect,
    telemetry,
    notice,
    target,
    throttle,
    stepThrottle,
    stop,
    lamp,
    toggleLamp,
    profile,
    changeProfile,
    settings,
    updateSettings,
    toggleAutopilot,
    volume,
    repeatMode,
    wakeLockPref,
    musicLoop,
    sound,
  } from "../ble/trainClient";

  const phases = ["Idle", "Departing", "Cruising", "Stopping", "At station"];
  function trip(i: number, n: number) {
    const next = [...$journey];
    next[i] = n;
    configureTrip(next);
  }
  $: samples = $historyData.samples;
  $: points = samples
    .filter((_, i) => !(i % Math.ceil(samples.length / 150)))
    .map(
      (s, i, a) =>
        (i * 300) / Math.max(1, a.length - 1) +
        "," +
        Math.min(58, Math.max(2, (4250 - s.mv) * 0.055)),
    )
    .join(" ");
  let settingsOpen = false;
  let actions: HTMLDivElement;
  let showStop = false;
  import { onMount } from "svelte";
  onMount(() => {
    const observer = new IntersectionObserver(
      ([entry]) => (showStop = entry.intersectionRatio < 0.9),
      { threshold: 0.9 },
    );
    observer.observe(actions);
    return () => observer.disconnect();
  });
  $: online = $connectionState === "Connected";
  $: disabled = !online || $telemetry.fault || $telemetry.locked;
  $: audioDisabled = !online || $telemetry.fault;
  $: battLevel = !online
    ? "off"
    : $telemetry.fault || $telemetry.battery < 20
      ? "low"
      : $telemetry.battery < 50
        ? "mid"
        : "ok";
  $: battFill = online ? Math.max(0, Math.min(100, $telemetry.battery)) : 0;
  $: activeSongId = online ? ($hasSong ? $telemetry.song : $musicLoop) : 0;
  $: activeSongName = songs.find((s) => s.id === activeSongId)?.name ?? "";

  const read = (e: Event) =>
    Number((e.currentTarget as HTMLInputElement).value);
  const fields = [
    ["accel", "Acceleration"],
    ["decel", "Deceleration"],
    ["cap", "Speed limit"],
  ] as const;

  const sfx = [
    { id: 1, icon: "♬", name: "Whistle" },
    { id: 2, icon: "♢", name: "Bell" },
  ];
  const songs = [
    { id: 8, icon: "♪", name: "Banjomus" },
    { id: 9, icon: "★", name: "Rudolf" },
    { id: 10, icon: "❄", name: "Driving Home" },
    { id: 11, icon: "♥", name: "Last Xmas" },
    { id: 4, icon: "✳", name: "Jingle Bells" },
    { id: 5, icon: "✦", name: "Merry Xmas" },
    { id: 6, icon: "☽", name: "Glade Jul" },
    { id: 7, icon: "❖", name: "Deck Halls" },
  ];

  function triggerSong(id: number) {
    if (audioDisabled || ($extended && !$catalog[id - 4])) return;
    if ($repeatMode || $settings.jukebox) {
      if (activeSongId === id) sound(3, id);
      else sound(2, id);
    } else {
      sound(1, id);
    }
  }

  function onKeydown(e: KeyboardEvent) {
    if (!online || e.ctrlKey || e.altKey || e.metaKey) return;
    if (e.repeat && e.key.toLowerCase() === "a") return;
    if (
      e.code === "Space" &&
      (e.target as HTMLElement)?.getAttribute("type") === "range"
    ) {
      e.preventDefault();
      stop();
      return;
    }
    const tag = (e.target as HTMLElement | null)?.tagName;
    if (tag === "INPUT" || tag === "SELECT" || tag === "TEXTAREA") return;
    if (e.code === "Space") {
      e.preventDefault();
      stop();
    } else if (e.key === "ArrowUp" || e.key === "w" || e.key === "W") {
      e.preventDefault();
      stepThrottle(5);
    } else if (e.key === "ArrowDown" || e.key === "s" || e.key === "S") {
      e.preventDefault();
      stepThrottle(-5);
    } else if (e.key === "a" || e.key === "A") {
      toggleAutopilot();
    } else if (e.key === "1") {
      sound(1, 1);
    } else if (e.key === "2") {
      sound(1, 2);
    } else if (e.key >= "3" && e.key <= "9") {
      const song = songs[Number(e.key) - 3];
      if (song) triggerSong(song.id);
    }
  }
</script>

<svelte:window
  onkeydown={onKeydown}
  onclick={(e) => {
    if ($haptics && (e.target as Element)?.closest("button"))
      navigator.vibrate?.(12);
  }}
/>

<header>
  <div class="brand">
    <span class="star">✳</span>
    <div>
      <h1>North Pole Railway</h1>
      <small>ENGINE № 01 &nbsp; / &nbsp; CHRISTMAS EXPRESS</small>
    </div>
  </div>
  <div class="tools">
    <span
      class="badge battery {battLevel}"
      title={online ? $telemetry.mv + " mV" : "Offline"}
    >
      <svg class="batt-icon" viewBox="0 0 28 15" aria-hidden="true">
        <rect
          x="1"
          y="1"
          width="22"
          height="13"
          rx="2.5"
          fill="none"
          stroke="currentColor"
          stroke-width="1.8"
        />
        <rect x="24" y="4.5" width="3" height="6" rx="1" fill="currentColor" />
        <rect
          x="3.5"
          y="3.5"
          width={(17 * battFill) / 100}
          height="8"
          rx="1"
          fill="currentColor"
        />
      </svg>
      <span
        >{online
          ? $telemetry.battery +
            "% · " +
            ($telemetry.mv / 1000).toFixed(2) +
            " V"
          : "— %"}</span
      >
    </span>
    <button
      class="btn"
      aria-expanded={settingsOpen}
      onclick={() => (settingsOpen = !settingsOpen)}>⚙ Settings</button
    >
    <button
      class="btn primary"
      disabled={$connectionState === "Connecting"}
      onclick={() => (online ? disconnect() : connect())}
      >{online
        ? "Disconnect"
        : $connectionState === "Connecting"
          ? "Connecting…"
          : "Connect"}</button
    >
  </div>
</header>

{#if $notice || (online && $telemetry.fault)}
  <div role="alert" class="alert-row">
    <span
      >{online && $telemetry.fault
        ? "Drive locked. Battery low or D0 wiring fault."
        : $notice}</span
    >
    {#if !online && $connectionState !== "Connecting"}
      <button class="btn mini primary" onclick={() => connect()}
        >Reconnect</button
      >
    {/if}
  </div>
{/if}

{#if settingsOpen}
  <section class="settings-panel" aria-label="Settings">
    <div class="row">
      <h2>Settings</h2>
      <button class="btn mini" onclick={() => (settingsOpen = false)}
        >Done</button
      >
    </div>
    <div class="settings-grid">
      <div class="settings-col">
        <small>TRAIN &amp; AUDIO</small>
        <label class="toggle"
          ><input type="checkbox" bind:checked={$day} />Daylight</label
        >
        <label class="toggle"
          ><input type="checkbox" bind:checked={$haptics} />Touch feedback</label
        >
        <label class="toggle">
          <input
            type="checkbox"
            disabled={online && !$hasSettings}
            checked={$settings.autoChug}
            onchange={(e) =>
              updateSettings({
                autoChug: (e.currentTarget as HTMLInputElement).checked,
              })}
          />
          <span>Auto-Chug with motor</span>
        </label>
        <label class="toggle">
          <input
            type="checkbox"
            disabled={online && !$hasSettings}
            checked={$settings.departArrival}
            onchange={(e) =>
              updateSettings({
                departArrival: (e.currentTarget as HTMLInputElement).checked,
              })}
          />
          <span>Departure whistle &amp; arrival bell</span>
        </label>
        <label class="toggle">
          <input
            type="checkbox"
            disabled={online && !$hasSettings}
            checked={$settings.keepRunning}
            onchange={(e) =>
              updateSettings({
                keepRunning: (e.currentTarget as HTMLInputElement).checked,
              })}
          />
          <span>Keep running when phone closes</span>
        </label>
        <label class="toggle">
          <input
            type="checkbox"
            checked={$wakeLockPref}
            onchange={(e) =>
              wakeLockPref.set((e.currentTarget as HTMLInputElement).checked)}
          />
          <span>Keep screen awake (Wake Lock)</span>
        </label>
        <label
          >Autopilot cruise<input
            type="range"
            disabled={online && !$hasSettings}
            min="25"
            max="70"
            value={$settings.autopilotSpeed}
            oninput={(e) => updateSettings({ autopilotSpeed: read(e) })}
          /><span>{Math.min($profile.cap, $settings.autopilotSpeed)}%</span
          ></label
        >
        {#if $extended}
          <small>JOURNEY · APPLIES AT DEPARTURE</small>
          <label
            >Route<select
              disabled={$settings.autopilot}
              value={$journey[0]}
              onchange={(e) => trip(0, +e.currentTarget.value)}
            >
              {#each ["Classic", "Gentle", "Scenic", "Express", "Christmas show"] as name, i}<option
                  value={i}>{name}</option
                >{/each}</select
            ></label
          >
          <label
            >Timer<select
              disabled={$settings.autopilot}
              value={$journey[1]}
              onchange={(e) => trip(1, +e.currentTarget.value)}
            >
              {#each [0, 15, 30, 60] as n}<option value={n}
                  >{n ? n + " min" : "Unlimited"}</option
                >{/each}</select
            ></label
          >
          <label
            >Station pause<select
              disabled={$settings.autopilot}
              value={$journey[2]}
              onchange={(e) => trip(2, +e.currentTarget.value)}
            >
              {#each [0, 5, 10, 20, 30, 60] as n}<option value={n}
                  >{n ? n + " s" : "6–10 s"}</option
                >{/each}</select
            ></label
          >
          <label class="toggle"
            ><input
              type="checkbox"
              disabled={$settings.autopilot}
              checked={!!$journey[3]}
              onchange={(e) => trip(3, +e.currentTarget.checked)}
            />Reverse after station stops</label
          >
        {/if}
        <button class="btn" aria-pressed={$lamp} {disabled} onclick={toggleLamp}
          >☼ Virtual 3D lamp</button
        >
      </div>
      <div class="settings-col">
        <small>DRIVING PROFILE</small>
        <div class="choices">
          {#each Object.entries(presets) as [name, p]}
            <button
              class="btn"
              aria-pressed={JSON.stringify(p) === JSON.stringify($profile)}
              onclick={() => changeProfile(p)}>{name}</button
            >
          {/each}
        </div>
        {#each fields as [key, title]}
          <label
            >{title}<input
              type="range"
              min={key === "cap" ? 20 : 1}
              max="100"
              value={$profile[key]}
              oninput={(e) => changeProfile({ ...$profile, [key]: read(e) })}
            /><span>{$profile[key]}{key === "cap" ? "%" : ""}</span></label
          >
        {/each}
        <label
          >Curve<select
            value={$profile.curve}
            onchange={(e) => changeProfile({ ...$profile, curve: read(e) })}
          >
            <option value={0}>Linear</option><option value={1}
              >Ease in/out</option
            ><option value={2}>Heavy steam</option></select
          ></label
        >
        {#if online}
          <small>BATTERY · FILTERED VOLTAGE</small>
          <svg viewBox="0 0 300 60" aria-label="Voltage history"
            ><polyline
              {points}
              fill="none"
              stroke="#85e5b3"
              stroke-width="2"
            /></svg
          >
          <p>
            Connected {clock(
              Math.floor(
                (($historyData.samples.at(-1)?.time || 0) -
                  $historyData.start) /
                  1000,
              ),
            )} · {$telemetry.battery - (samples[0]?.pct ?? 0)} points · {$historyData.range() ||
              "Estimating runtime"}
          </p>
          <small>DIAGNOSTICS · TELEMETRY {$age.toFixed(1)} s AGO</small>
          {#if $info}<p>
              {$firmwareVersion} · Protocol v{$info.version} · Uptime {clock(
                $info.uptime,
              )} · {$info.heap} KiB free · Reset code {$info.reset}
            </p>
            <p>
              Audio · {$info.underruns} empty samples · {$info.clips} clipped samples
            </p>{/if}
        {/if}
      </div>
    </div>
  </section>
{/if}
{#if online}
  <div class="connection-line">
    <span
      >{$observing
        ? "Observing · Set throttle to take over. "
        : ""}{$settings.autopilot || $settings.keepRunning
        ? "Continues after disconnect"
        : "Auto-stop on disconnect"}</span
    >
    {#if $historyData.low}<span>Low battery</span>{/if}
    {#if $age > 1.6}<span>Delayed telemetry</span>{/if}
    {#if showStop}<button class="btn stop floating" onclick={stop}
        >■ STOP</button
      >{/if}
  </div>
{/if}
<div class="layout">
  <section class="view" class:day={$day}>
    <TrainCanvas />
    <div class="tag" class:live={online}>
      ● &nbsp;{$settings.autopilot
        ? $info
          ? phases[$info.phase]
          : "Autopilot"
        : $connectionState}
      {#if $settings.autopilot && $info?.next}
        · {clock($info.next)}{/if}
    </div>
    <div class="meter">
      <small>LIVE DRIVE</small><strong
        >{online ? $telemetry.speed : "—"}<i>%</i></strong
      >
    </div>
    <button
      class="btn autopilot-btn"
      aria-pressed={$settings.autopilot}
      disabled={disabled || !$hasSettings}
      onclick={toggleAutopilot}
      >★ {$settings.autopilot ? "Autopilot ON" : "Autopilot"}</button
    >
  </section>

  <section class="drive">
    <div class="row">
      <h2>Throttle</h2>
      <output>{$target > 0 ? "+" : ""}{$target}%</output>
    </div>
    <input
      class="slider"
      aria-label="Throttle"
      type="range"
      min={-$profile.cap}
      max={$profile.cap}
      value={$target}
      {disabled}
      oninput={(e) => throttle(read(e))}
      onchange={(e) => throttle(read(e))}
    />
    <div class="row">
      <small>REVERSE</small><small>0</small><small>FORWARD</small>
    </div>
    {#if $settings.autopilot && $info?.left}<small
        >Journey remaining {clock($info.left)}</small
      >{/if}
    <div class="quick-speeds">
      <button class="btn" {disabled} onclick={() => stepThrottle(-5)}>−</button>
      <button class="btn" {disabled} onclick={() => throttle(25)}>Slow</button>
      <button class="btn" {disabled} onclick={() => throttle(50)}>Cruise</button
      >
      <button class="btn" {disabled} onclick={() => throttle(80)}>Fast</button>
      <button class="btn" {disabled} onclick={() => stepThrottle(5)}>+</button>
    </div>
    <div class="actions" bind:this={actions}>
      <button class="btn" {disabled} onclick={() => throttle(0)}
        >Coast to 0</button
      >
      <button class="btn stop" disabled={!online} onclick={stop}
        >■ &nbsp; STOP</button
      >
    </div>
  </section>

  <section class="sounds">
    <div class="row">
      <h2>Soundboard</h2>
      <small
        >{activeSongName
          ? "♫ " + activeSongName
          : $telemetry.audio
            ? "● PLAYING"
            : "QUIET"}</small
      >
    </div>
    <fieldset disabled={audioDisabled}>
      <div class="sound-group">
        <div class="group-head">
          <small>SOUND EFFECTS</small>
        </div>
        <div class="effects sfx">
          {#each sfx as item}
            <button class="btn" onclick={() => sound(1, item.id)}
              ><b>{item.icon}</b>{item.name}</button
            >
          {/each}
        </div>
      </div>

      <hr class="sound-divider" />

      <div class="sound-group">
        <div class="group-head">
          <small>CHRISTMAS MUSIC</small>
          <div class="sound-bar">
            <button
              class="btn mini"
              aria-pressed={$repeatMode}
              disabled={audioDisabled}
              onclick={() => repeatMode.update((v) => !v)}>↻ Loop</button
            >
            <button
              class="btn mini"
              aria-pressed={$settings.jukebox}
              disabled={audioDisabled || !$hasSettings}
              onclick={() => updateSettings({ jukebox: !$settings.jukebox })}
              >♫ Jukebox</button
            >
            <button
              class="btn mini"
              disabled={audioDisabled}
              onclick={() => sound(5)}>⏭ Next</button
            >
            <button
              class="btn mini stop-audio"
              disabled={audioDisabled}
              onclick={() => sound(4)}>■ Stop</button
            >
          </div>
        </div>
        <Library {songs} active={activeSongId} choose={triggerSong} />
      </div>

      <label
        >Volume<input
          type="range"
          value={$volume}
          oninput={(e) => {
            $volume = read(e);
            sound(0);
          }}
        /><span>{$volume}%</span></label
      >
    </fieldset>
  </section>
</div>

<footer>
  {online
    ? $telemetry.locked
      ? "Waiting for neutral…"
      : $settings.keepRunning || $settings.autopilot
        ? "Train continues without the phone."
        : "Auto-stop on tab close · Adjust in Settings."
    : "Switch on the train, then connect to XmasTrain."} &nbsp; · &nbsp;
  <a
    href="https://github.com/Nephim/xmas-train-upgrade/blob/main/docs/WIRING.md"
    >Wiring guide ↗</a
  >
</footer>
