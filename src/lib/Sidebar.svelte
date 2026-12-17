<script lang="ts">
  // The window's left side: the PSP and how things stand on it, the pages, and the version.
  import { headline } from './format.ts'
  import { app, go, select } from './store.svelte.ts'
  import type { Page } from './types.ts'
  import Icon from './Icon.svelte'

  const pages: { page: Page; name: string; icon: string; needs: boolean }[] = [
    { page: 'overview', name: 'Overview', icon: 'home', needs: true },
    { page: 'stick', name: 'Stick', icon: 'stick', needs: true },
    { page: 'help', name: 'Help', icon: 'help', needs: false },
  ]

  const news = $derived(app.status ? headline(app.status, app.canInstall) : null)
</script>

<nav class="side" aria-label="PSP-Calibrate">
  <div class="device" class:none={!app.stick}>
    {#if app.stick}
      <div class="who">
        <span class="tile"><Icon name="psp" size={19} stroke={1.9} /></span>
        <span class="names">
          <span class="name clip" title={app.stick.name}>{app.stick.name}</span>
          <span class="place clip" title={app.stick.place}>{app.stick.folder ? 'Folder' : 'Connected'} · {app.stick.place}</span>
        </span>
      </div>
      {#if news}
        <p class="news"><span class="dot {news.tone}"></span>{news.title}</p>
      {/if}
      {#if app.sticks.length > 1}
        <select class="choice other" aria-label="Show another PSP" value={app.stick.root} onchange={(e) => select(e.currentTarget.value)}>
          {#each app.sticks as stick (stick.root)}
            <option value={stick.root}>{stick.name} ({stick.place})</option>
          {/each}
        </select>
      {/if}
    {:else}
      <div class="who">
        <span class="tile off"><Icon name="psp" size={19} stroke={1.9} /></span>
        <span class="names">
          <span class="name">No PSP</span>
          <span class="place">Waiting for USB mode</span>
        </span>
      </div>
    {/if}
  </div>

  {#each pages as p (p.page)}
    <button class="item" class:active={app.page === p.page} disabled={p.needs && !app.stick} onclick={() => go(p.page)}>
      <span class="glyph"><Icon name={p.icon} size={17} /></span>
      <span class="name clip">{p.name}</span>
    </button>
  {/each}

  <div class="spacer"></div>
  {#if app.version}<p class="version">Version {app.version}</p>{/if}
</nav>

<style>
  .side {
    display: flex;
    flex-direction: column;
    gap: 2px;
    min-height: 0;
    padding: 10px 10px 12px;
    overflow-y: auto;
  }

  /* The PSP: a card in the app's colour. */
  .device {
    margin-bottom: 6px;
    padding: 11px 12px;
    border: 1px solid var(--line);
    border-radius: 13px;
    background: linear-gradient(160deg, color-mix(in oklab, var(--accent), transparent 90%), transparent 62%), var(--ink-2);
  }
  .device.none {
    background: var(--ink-2);
  }
  .who {
    display: flex;
    align-items: center;
    gap: 10px;
  }
  .tile {
    display: grid;
    place-items: center;
    flex: none;
    width: 34px;
    height: 34px;
    border-radius: 10px;
    background: linear-gradient(140deg, color-mix(in oklab, var(--accent), white 24%), color-mix(in oklab, var(--accent), black 26%));
    color: var(--ink-0);
    box-shadow: inset 0 1px 0 rgb(255 255 255 / 0.3);
  }
  .tile.off {
    background: var(--ink-4);
    color: var(--text-3);
    box-shadow: none;
  }
  .names {
    display: grid;
    min-width: 0;
    line-height: 1.3;
  }
  .names .name {
    font-weight: 650;
  }
  .place {
    color: var(--text-3);
    font-size: 12px;
  }
  .news {
    display: flex;
    align-items: center;
    gap: 9px;
    margin-top: 12px;
    color: var(--text-2);
    font-size: 12.5px;
    font-weight: 600;
  }
  .other {
    width: 100%;
    margin-top: 10px;
  }

  .item {
    display: flex;
    align-items: center;
    gap: 10px;
    flex: none;
    height: 32px;
    padding: 0 10px 0 8px;
    border: 0;
    border-radius: 9px;
    background: none;
    color: var(--text-2);
    font-weight: 550;
    text-align: left;
    cursor: pointer;
    transition:
      background 0.12s,
      color 0.12s;
  }
  .item:hover:not(:disabled) {
    background: rgb(255 255 255 / 0.05);
    color: var(--text);
  }
  .item.active:not(:disabled) {
    background: rgb(255 255 255 / 0.08);
    color: var(--text);
  }
  .item.active:not(:disabled) .glyph {
    color: var(--accent);
  }
  .item:disabled {
    color: var(--text-3);
    opacity: 0.55;
    cursor: default;
  }
  .glyph {
    display: grid;
    place-items: center;
    width: 24px;
    height: 24px;
  }
  .item .name {
    flex: 1;
  }
  .spacer {
    flex: 1;
    min-height: 10px;
  }
  .version {
    margin: 4px 2px 0 10px;
    color: var(--text-3);
    font-size: 12px;
  }
</style>
