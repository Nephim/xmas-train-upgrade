<script lang="ts">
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

  let settingsOpen = false;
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
  $: activeSongId = online ? ($telemetry.song || $musicLoop) : 0;
  $: activeSongName =
    songs.find((s) => s.id === activeSongId)?.name ?? "";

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
    if ($repeatMode || $settings.jukebox) {
      if ($musicLoop === id) sound(3, id);
      else sound(2, id);
    } else {
      sound(1, id);
    }
  }

  function onKeydown(e: KeyboardEvent) {
    if (!online) return;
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

<svelte:window onkeydown={onKeydown} />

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
          ? $telemetry.battery + "% · " + ($telemetry.mv / 1000).toFixed(2) + " V"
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
      <button class="btn mini primary" onclick={connect}>Reconnect</button>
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
        <label class="toggle">
          <input
            type="checkbox"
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
            min="25"
            max="70"
            value={$settings.autopilotSpeed}
            oninput={(e) => updateSettings({ autopilotSpeed: read(e) })}
          /><span>{$settings.autopilotSpeed}%</span></label
        >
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
      </div>
    </div>
  </section>
{/if}

<div class="layout">
  <section class="view">
    <TrainCanvas />
    <div class="tag" class:live={online}>
      ● &nbsp;{$settings.autopilot ? "Autopilot" : $connectionState}
    </div>
    <div class="meter">
      <small>LIVE DRIVE</small><strong
        >{online ? $telemetry.speed : "—"}<i>%</i></strong
      >
    </div>
    <button
      class="btn autopilot-btn"
      aria-pressed={$settings.autopilot}
      {disabled}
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
    <div class="quick-speeds">
      <button class="btn" {disabled} onclick={() => stepThrottle(-5)}>−</button>
      <button class="btn" {disabled} onclick={() => throttle(25)}>Slow</button>
      <button class="btn" {disabled} onclick={() => throttle(50)}>Cruise</button>
      <button class="btn" {disabled} onclick={() => throttle(80)}>Fast</button>
      <button class="btn" {disabled} onclick={() => stepThrottle(5)}>+</button>
    </div>
    <div class="actions">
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
              disabled={audioDisabled}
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
        <div class="effects songs">
          {#each songs as song}
            <button
              class="btn"
              aria-pressed={activeSongId === song.id}
              onclick={() => triggerSong(song.id)}
              ><b>{song.icon}</b>{song.name}</button
            >
          {/each}
        </div>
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
        ? "Keep-running active — safe to lock phone."
        : "Auto-stop on tab close · Adjust in Settings."
    : "Switch on the train, then connect to XmasTrain."} &nbsp; · &nbsp;
  <a
    href="https://github.com/Nephim/xmas-train-upgrade/blob/main/docs/WIRING.md"
    >Wiring guide ↗</a
  >
</footer>
