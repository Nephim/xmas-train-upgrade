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
    stop,
    lamp,
    toggleLamp,
    profile,
    changeProfile,
    volume,
    loop,
    musicLoop,
    sound,
  } from "../ble/trainClient";
  let repeatMode = true;
  $: online = $connectionState === "Connected";
  $: disabled = !online || $telemetry.fault || $telemetry.locked;
  $: battLevel = !online
    ? "off"
    : $telemetry.fault || $telemetry.battery < 20
      ? "low"
      : $telemetry.battery < 50
        ? "mid"
        : "ok";
  $: battFill = online ? Math.max(0, Math.min(100, $telemetry.battery)) : 0;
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
    { id: 3, icon: "↻", name: "Chug" },
  ];
  const songs = [
    { id: 4, icon: "✳", name: "Jingle Bells" },
    { id: 5, icon: "★", name: "Merry Xmas" },
    { id: 6, icon: "☽", name: "Silent Night" },
    { id: 7, icon: "❄", name: "Deck Halls" },
  ];
  function triggerSong(id: number) {
    if (repeatMode) {
      if ($musicLoop === id) sound(3, id);
      else sound(2, id);
    } else {
      sound(1, id);
    }
  }
</script>

<header>
  <div class="brand">
    <span class="star">✳</span>
    <div>
      <h1>North Pole Railway</h1>
      <small>ENGINE № 01 &nbsp; / &nbsp; CHRISTMAS EXPRESS</small>
    </div>
  </div>
  <div class="tools">
    <span class="badge battery {battLevel}" title={online ? $telemetry.mv + " mV" : "Offline"}>
      <svg class="batt-icon" viewBox="0 0 28 15" aria-hidden="true">
        <rect x="1" y="1" width="22" height="13" rx="2.5" fill="none" stroke="currentColor" stroke-width="1.8" />
        <rect x="24" y="4.5" width="3" height="6" rx="1" fill="currentColor" />
        <rect class="batt-fill" x="3.5" y="3.5" width={(17 * battFill) / 100} height="8" rx="1" fill="currentColor" />
      </svg>
      <span>{online
        ? $telemetry.battery + "% · " + ($telemetry.mv / 1000).toFixed(2) + " V"
        : "— %"}</span>
    </span>
    <button class="btn" aria-pressed={$lamp} {disabled} onclick={toggleLamp}
      >☼ Virtual lamp</button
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
{#if $notice || (online && $telemetry.fault)}<p role="alert">
    {online && $telemetry.fault
      ? "Drive locked. Check battery voltage and D0 wiring."
      : $notice}
  </p>{/if}
<div class="layout">
  <section class="view">
    <TrainCanvas />
    <div class="tag" class:live={online}>● &nbsp;{$connectionState}</div>
    <div class="meter">
      <small>LIVE DRIVE</small><strong
        >{online ? $telemetry.speed : "—"}<i>%</i></strong
      >
    </div>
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
      <div class="sound-meta">
        <small>{$telemetry.audio ? "● PLAYING" : "QUIET"}</small>
        <button
          class="btn mini"
          aria-pressed={repeatMode}
          {disabled}
          onclick={() => (repeatMode = !repeatMode)}>↻ Loop songs</button
        >
        <button class="btn mini" {disabled} onclick={() => sound(4)}>Mute</button>
      </div>
    </div>
    <fieldset {disabled}>
      <div class="effects sfx">
        {#each sfx as item}
          <button
            class="btn"
            aria-pressed={item.id === 3 ? $loop : undefined}
            onclick={() =>
              item.id === 3 ? sound($loop ? 3 : 2, 3) : sound(1, item.id)}
            ><b>{item.icon}</b>{item.name}</button
          >
        {/each}
      </div>
      <div class="effects songs">
        {#each songs as song}
          <button
            class="btn"
            aria-pressed={$musicLoop === song.id}
            onclick={() => triggerSong(song.id)}
            ><b>{song.icon}</b>{song.name}</button
          >
        {/each}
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
  <section class="profiles">
    <h2>Driving profile</h2>
    <fieldset {disabled}>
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
          <option value={0}>Linear</option><option value={1}>Ease in/out</option
          ><option value={2}>Heavy steam</option></select
        ></label
      >
    </fieldset>
  </section>
</div>
<footer>
  {online
    ? $telemetry.locked
      ? "Waiting for neutral…"
      : "Keep this tab visible while driving."
    : "Switch on the train, then connect to XmasTrain."} &nbsp; · &nbsp;
  <a
    href="https://github.com/Nephim/xmas-train-upgrade/blob/main/docs/WIRING.md"
    >Wiring guide ↗</a
  >
</footer>
