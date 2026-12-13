<script lang="ts">
  import {
    catalog,
    extended,
    liveQueue,
    playQueue,
    telemetry,
    info,
  } from "../ble/trainClient";
  import { clock } from "../ble/protocol";
  export let songs: { name: string; id: number }[];
  export let active: number;
  export let choose: (id: number) => void;
  let open = false,
    draft: number[] = [],
    mode = 1,
    title = "",
    drag = -1;
  const key = "railway.playlists.v1";
  let saved: Record<string, number[]> = {};
  try {
    saved = JSON.parse(localStorage.getItem(key) || "{}") || {};
  } catch {}
  let message = "";
  $: if (!$extended) {
    open = false;
    draft = [];
  }
  $: if ($extended && draft.some((id) => !$catalog[id - 4]))
    draft = draft.filter((id) => $catalog[id - 4]);
  $: available = songs.filter((s) => !$extended || $catalog[s.id - 4]);
  $: selected = available.find((s) => s.id === active);
  $: duration = $catalog[active - 4] || 0;
  $: elapsed = Math.min(duration, $info?.elapsed || 0);
  const colors = [
    "#9a4042",
    "#306957",
    "#384f81",
    "#87452c",
    "#854567",
    "#216977",
    "#78562e",
    "#963735",
  ];
  const motifs = ["♢", "✳", "☾", "❄", "♫", "★", "♞", "♥"];
  function move(i: number, j: number) {
    if (i < 0 || j < 0 || i >= draft.length || j >= draft.length) return;
    const next = [...draft];
    next.splice(j, 0, ...next.splice(i, 1));
    draft = next;
  }
  function save() {
    if (!title.trim()) return;
    saved = { ...saved, [title.trim()]: [...draft] };
    try {
      localStorage.setItem(key, JSON.stringify(saved));
      message = "Saved on this device";
    } catch {
      message = "Device storage unavailable";
    }
  }
  function shuffle() {
    let list = draft.length ? [...draft] : available.map((s) => s.id);
    for (let i = list.length - 1; i > 0; i--) {
      const j = Math.floor(Math.random() * (i + 1));
      [list[i], list[j]] = [list[j], list[i]];
    }
    draft = list;
  }
</script>

{#snippet cover(id: number)}
  <svg width="48" height="48" viewBox="0 0 48 48" aria-hidden="true">
    <rect width="48" height="48" rx="8" fill={colors[id - 4]} />
    <path fill="#fff5df" opacity=".8" d="M0 39Q14 31 26 38T48 32V48H0Z" />
    <path fill="#092e31" d="M3 42L10 22L17 42ZM32 40L38 19L45 40Z" />
    <text x="23" y="26" text-anchor="middle" fill="#ffe2aa" font-size="21"
      >{motifs[id - 4]}</text
    >
    <path stroke="white" d="M7 10h2m29 3h2M24 5h1M16 17h1" />
  </svg>
{/snippet}
{#if $extended}
  <div class="strip">
    {@render cover(selected?.id || 5)}
    <div class="details">
      <small>{selected ? "NOW PLAYING" : "ON BOARD"}</small>
      <div>{selected?.name || available.length + " Christmas tracks"}</div>
      {#if selected && duration}<progress max={duration} value={elapsed}
        ></progress> <small>{clock(elapsed)} / {clock(duration)}</small>{/if}
    </div>
    <button
      class="btn"
      aria-expanded={open}
      onclick={() => {
        open = !open;
        if (open && !draft.length) draft = [...$liveQueue];
      }}>{open ? "Done" : "Queue"}</button
    >
  </div>
{/if}
<div class:editing={open} class="library">
  <div class="tracks">
    {#each available as song}
      <div class="track">
        <button
          class="btn song"
          aria-pressed={active === song.id}
          onclick={() => choose(song.id)}
        >
          {@render cover(song.id)}
          <span
            >{song.name}<small
              >{song.id >= 8 ? "Recording" : "Synthesized"}
              {$catalog[song.id - 4]
                ? " · " + clock($catalog[song.id - 4])
                : ""}</small
            ></span
          >
        </button>
        {#if open}<button
            class="btn"
            aria-label={"Add " + song.name}
            disabled={draft.includes(song.id)}
            onclick={() => (draft = [...draft, song.id])}
            >{draft.includes(song.id) ? "✓" : "+"}</button
          >{/if}
      </div>
    {/each}
  </div>
  {#if open && $extended}
    <div class="queue">
      <div class="row">
        <h2>Up next</h2>
        <button class="btn mini" onclick={shuffle}>Shuffle</button>
      </div>
      {#if !draft.length}<p>
          Tap + to build a playlist or shuffle all tracks.
        </p>{/if}
      {#each draft as id, i}
        <div
          class="item"
          class:current={$telemetry.song === id}
          role="group"
          draggable="true"
          ondragstart={() => (drag = i)}
          ondragover={(e) => e.preventDefault()}
          ondrop={() => {
            move(drag, i);
            drag = -1;
          }}
        >
          <span>{i + 1} · {songs.find((s) => s.id === id)?.name}</span>
          <button
            class="btn mini"
            aria-label="Move up"
            disabled={!i}
            onclick={() => move(i, i - 1)}>↑</button
          >
          <button
            class="btn mini"
            aria-label="Move down"
            disabled={i === draft.length - 1}
            onclick={() => move(i, i + 1)}>↓</button
          >
          <button
            class="btn mini"
            aria-label="Remove"
            onclick={() => (draft = draft.filter((x) => x !== id))}>×</button
          >
        </div>
      {/each}
      <div class="item">
        <select aria-label="Repeat" bind:value={mode}
          ><option value={0}>Play once</option><option value={1}
            >Repeat list</option
          ><option value={2}>Repeat one</option></select
        >
        <button
          class="btn primary"
          disabled={!draft.length}
          onclick={() => {
            playQueue(draft, mode);
            open = false;
          }}>Play queue</button
        >
      </div>
      <div class="item">
        <input
          aria-label="Playlist name"
          placeholder="Playlist name"
          maxlength="32"
          bind:value={title}
        /><button
          class="btn"
          disabled={!title.trim() || !draft.length}
          onclick={save}>Save</button
        >
      </div>
      {#each Object.keys(saved) as name}
        <button
          class="btn mini"
          onclick={() => {
            title = name;
            draft = saved[name].filter((id) =>
              available.some((s) => s.id === id),
            );
            message = "";
          }}>{name}</button
        >
      {/each}
      <small>{message}</small>
    </div>
  {/if}
</div>

<style>
  .strip,
  .item,
  .track,
  .song {
    display: flex;
    align-items: center;
    gap: 8px;
    min-width: 0;
  }
  .strip {
    margin: 14px 0;
    background: #092427;
    padding: 12px;
    border-radius: 12px;
    gap: 14px;
  }
  .details,
  .item span,
  .song {
    flex: 1;
  }
  .song {
    padding: 7px;
    text-align: left;
    gap: 10px;
  }
  .song small {
    display: block;
    color: inherit;
    opacity: 0.8;
    letter-spacing: 0;
    font-size: 11px;
  }
  .library,
  .tracks {
    display: grid;
    gap: 9px;
  }
  .tracks {
    grid-template-columns: repeat(4, minmax(0, 1fr));
    align-content: start;
  }
  .editing {
    grid-template-columns: 1.3fr 1fr;
  }
  .editing .tracks {
    grid-template-columns: 1fr;
  }
  .queue {
    background: #092427;
    border-radius: 14px;
    padding: 12px;
    min-width: 0;
  }
  .item {
    margin: 9px 0;
    justify-content: space-between;
  }
  .item input {
    background: #163b40;
    border-radius: 8px;
    padding: 8px;
  }
  .current {
    color: var(--gold);
  }
  progress {
    height: 5px;
    width: min(55%, 220px);
    accent-color: var(--gold);
  }
  svg {
    flex-shrink: 0;
  }
  @media (max-width: 900px) {
    .tracks {
      grid-template-columns: repeat(2, minmax(0, 1fr));
    }
  }
  @media (max-width: 710px) {
    .editing {
      grid-template-columns: 1fr;
    }
    .queue {
      order: -1;
    }
    .song {
      font-size: 12px;
      gap: 6px;
    }
    .song svg {
      width: 32px;
    }
    .strip {
      padding: 8px;
      gap: 7px;
    }
    .strip .btn {
      padding: 7px;
    }
  }
</style>
