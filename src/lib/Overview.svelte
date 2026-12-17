<script lang="ts">
  // How PSP-Calibrate is set up on the PSP: the one thing to do next, what is on the stick,
  // where the plugin runs, and how to take it off again.
  import { drift, headline, measuredOn, showIn, staysOff } from './format.ts'
  import { app, go, install, refresh, remove, setPlace, showBackups, turnOff } from './store.svelte.ts'
  import type { FileState } from './types.ts'
  import Icon from './Icon.svelte'

  const status = $derived(app.status!)
  const news = $derived(headline(status, app.canInstall))
  const installed = $derived(status.plugin !== 'missing')
  const needsInstall = $derived(!installed || (app.canInstall && (status.earlier || status.plugin === 'different' || status.app !== 'current')))
  const calibration = $derived(status.settings.state === 'ok' ? status.settings.calibration : null)

  const fileWords: Record<FileState, string> = { missing: 'Not on the PSP', current: 'Installed', different: 'Another version' }
  const fileTone: Record<FileState, string> = { missing: '', current: 'ok', different: 'warn' }
</script>

<div class="page">
  <div class="page-head">
    <div>
      <h1 class="page-title">Overview</h1>
      <p class="page-sub">A fix for a drifting stick that the PSP runs by itself, in every game.</p>
    </div>
    <button class="btn btn-ghost btn-s" disabled={app.busy} onclick={refresh}><Icon name="refresh" size={14} />Read again</button>
  </div>

  <section class="hero surface {news.tone}" aria-live="polite">
    <div class="news">
      <span class="dot {news.tone}"></span>
      <div>
        <h2>{news.title}</h2>
        <p>{news.text}</p>
      </div>
    </div>
    <div class="act">
      {#if needsInstall}
        {#if status.styleUnsure && status.lines.length === 0}
          <label class="kind">
            Custom firmware
            <select class="choice" bind:value={app.style}>
              <option value="ark">ARK-4 (PLUGINS.TXT)</option>
              <option value="classic">PRO or ME (game.txt)</option>
            </select>
          </label>
        {/if}
        <button class="btn btn-primary" disabled={app.busy || !app.canInstall} onclick={() => install(status.home)}>
          <Icon name="download" size={16} />{installed ? 'Update the PSP' : 'Install on the PSP'}
        </button>
      {:else if !status.games}
        <button class="btn btn-primary" disabled={app.busy} onclick={() => setPlace('games', true)}><Icon name="power" size={16} />Switch on</button>
      {:else if calibration}
        <button class="btn btn-ghost" onclick={() => go('stick')}>Adjust the correction<Icon name="chevron-right" size={15} /></button>
      {/if}
    </div>
    {#if !app.canInstall}
      <p class="note">This copy of PSP-Calibrate was built without the PSP's files, so it can show and change what is on the PSP but not install.</p>
    {/if}
  </section>

  <h2 class="section-title">On the PSP</h2>
  <div class="rows surface">
    <div class="row">
      <span class="glyph"><Icon name="cable" size={18} /></span>
      <div class="what">
        <strong>The plugin</strong>
        <span class="clip mono muted">{status.paths.plugin}</span>
      </div>
      <span class="pill"><span class="dot {fileTone[status.plugin]}"></span>{fileWords[status.plugin]}</span>
    </div>
    <div class="row">
      <span class="glyph"><Icon name="psp" size={18} /></span>
      <div class="what">
        <strong>The calibration app</strong>
        <span class="clip muted">On the PSP in Game, Memory Stick: <span class="mono">{status.paths.app}</span></span>
      </div>
      <span class="pill"><span class="dot {fileTone[status.app]}"></span>{fileWords[status.app]}</span>
    </div>
    <div class="row">
      <span class="glyph"><Icon name="stick" size={18} /></span>
      <div class="what">
        <strong>The calibration</strong>
        {#if calibration}
          {@const d = drift(calibration)}
          <span class="clip muted">
            Measured {measuredOn(calibration.date) || 'on the PSP'} · rest point {calibration.centerX}, {calibration.centerY}
            ({d.total}% off centre) ·
            {calibration.format === 1 ? `dead zone ${calibration.deadzone}% · by version 0.1.0, calibrate again` : `stays off ${staysOff(calibration)}`}
          </span>
        {:else if status.settings.state === 'bad'}
          <span class="clip muted">{status.settings.reason} The plugin leaves the stick as it is.</span>
        {:else}
          <span class="clip muted">Made on the PSP: start PSP-Calibrate there and choose Calibrate.</span>
        {/if}
      </div>
      {#if calibration}
        <span class="pill"><span class="dot ok"></span>Calibrated</span>
      {:else if status.settings.state === 'bad'}
        <span class="pill"><span class="dot danger"></span>Damaged</span>
      {:else}
        <span class="pill"><span class="dot"></span>Not yet</span>
      {/if}
    </div>
  </div>

  <h2 class="section-title">Where it runs</h2>
  <div class="rows surface">
    <div class="row">
      <span class="glyph"><Icon name="gamepad" size={18} /></span>
      <div class="what">
        <strong>Games and homebrew</strong>
        <span class="muted">Every game and homebrew app, the calibration app among them.</span>
      </div>
      <button
        class="switch"
        role="switch"
        aria-checked={status.games}
        aria-label="Games and homebrew"
        disabled={app.busy || !installed}
        onclick={() => setPlace('games', !status.games)}
      ></button>
    </div>
    <div class="row">
      <span class="glyph"><Icon name="home" size={18} /></span>
      <div class="what">
        <strong>The home screen</strong>
        <span class="muted">
          Only if the stick drifts there too, such as the web browser's pointer moving by itself. The home
          screen hardly uses the stick, and a plugin there runs the whole time the PSP is on.
        </span>
      </div>
      <button
        class="switch"
        role="switch"
        aria-checked={status.home}
        aria-label="The home screen"
        disabled={app.busy || !installed}
        onclick={() => setPlace('home', !status.home)}
      ></button>
    </div>
    {#if status.lines.length > 0}
      <div class="row lines">
        <span class="glyph"></span>
        <div class="what">
          {#each status.lines as line (line.list + line.line)}
            <span class="clip mono muted" title="Line {line.line + 1} of {line.list}">{line.list}: {line.runlevel}, {line.path}, {line.enabled ? 'on' : 'off'}</span>
          {/each}
        </div>
      </div>
    {/if}
  </div>

  {#if installed}
    <h2 class="section-title">Taking it off</h2>
    <div class="rows surface">
      <div class="row">
        <span class="glyph"><Icon name="power" size={18} /></span>
        <div class="what">
          <strong>Switch off</strong>
          <span class="muted">Games get the stick as it is again. Everything stays on the PSP for later.</span>
        </div>
        <button class="btn btn-ghost btn-s" disabled={app.busy || (!status.games && !status.home)} onclick={turnOff}>Switch off</button>
      </div>
      <div class="row">
        <span class="glyph"><Icon name="trash" size={18} /></span>
        <div class="what">
          <strong>Remove from the PSP</strong>
          <span class="muted">Deletes the plugin, its calibration and the app, and takes its lines out of the plugin list.</span>
        </div>
        <button class="btn btn-ghost btn-s danger" disabled={app.busy} onclick={remove}>Remove</button>
      </div>
    </div>
  {/if}

  <p class="backups">
    <Icon name="archive" size={15} />
    <span>Every file this app changes or deletes on the PSP is copied to this computer first.</span>
    <button class="btn btn-quiet btn-s" onclick={showBackups}>{showIn(app.fileManager)}</button>
  </p>
</div>

<style>
  .hero {
    display: grid;
    grid-template-columns: minmax(0, 1fr) auto;
    align-items: center;
    gap: 14px 24px;
    padding: 22px 24px;
  }
  .hero.ok {
    background: linear-gradient(160deg, color-mix(in oklab, var(--accent), transparent 88%), transparent 60%), var(--ink-2);
  }
  .news {
    display: flex;
    align-items: baseline;
    gap: 14px;
  }
  .news .dot {
    position: relative;
    top: -3px;
  }
  .news h2 {
    font-size: 21px;
  }
  .news p {
    margin-top: 4px;
    color: var(--text-2);
  }
  .act {
    display: flex;
    align-items: center;
    gap: 12px;
  }
  .kind {
    display: grid;
    gap: 4px;
    color: var(--text-3);
    font-size: 12px;
  }
  .note {
    grid-column: 1 / -1;
    color: var(--warn);
    font-size: 13px;
  }
  .glyph {
    display: grid;
    place-items: center;
    flex: none;
    width: 34px;
    height: 34px;
    border-radius: 10px;
    background: rgb(255 255 255 / 0.04);
    color: var(--text-2);
  }
  .lines .glyph {
    background: none;
  }
  .what {
    display: grid;
    flex: 1;
    gap: 2px;
    min-width: 0;
  }
  .what strong {
    font-weight: 600;
  }
  .what .muted {
    font-size: 13px;
  }
  .lines .what .mono {
    font-size: 12px;
  }
  .pill .dot {
    width: 7px;
    height: 7px;
    box-shadow: none;
  }
  .danger:not(:disabled) {
    color: var(--danger);
  }
  .backups {
    display: flex;
    align-items: center;
    gap: 10px;
    margin-top: 24px;
    color: var(--text-3);
    font-size: 13px;
  }
  .backups span {
    flex: 1;
  }
  @container (max-width: 700px) {
    .hero {
      grid-template-columns: minmax(0, 1fr);
    }
  }
</style>
