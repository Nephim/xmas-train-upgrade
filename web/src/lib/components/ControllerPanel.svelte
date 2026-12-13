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
    sound,
  } from "../ble/trainClient";
  $: online = $connectionState === "Connected";
  $: disabled = !online || $telemetry.fault || $telemetry.locked;
  const read = (e: Event) =>
    Number((e.currentTarget as HTMLInputElement).value);
  const fields = [
    ["accel", "Acceleration"],
    ["decel", "Deceleration"],
    ["cap", "Speed limit"],
  ] as const;
  const effects = ["Whistle", "Bell", "Chug", "Jingle"];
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
    <span class="badge" title={$telemetry.mv + " mV"}
      >{online
        ? $telemetry.battery + "% · " + ($telemetry.mv / 1000).toFixed(2) + " V"
        : "— %"}</span
    >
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
      <small>{$telemetry.audio ? "● PLAYING" : "QUIET"}</small>
    </div>
    <fieldset {disabled}>
      <div class="effects">
        {#each effects as name, i}
          <button
            class="btn"
            aria-pressed={i === 2 ? $loop : undefined}
            onclick={() =>
              i === 2 ? sound($loop ? 3 : 2, 3) : sound(1, i + 1)}
            ><b>{["♬", "♢", "↻", "✳"][i]}</b>{name}</button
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
