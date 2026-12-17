<script lang="ts">
  // The calibration: what the calibration app measured on the PSP, drawn, and the choices of how
  // much correction games get, with a preview worked out exactly as the plugin works it out.
  import { correct, ONE, prepare, zoneAt, type Map } from './correct.ts'
  import { drift, measuredOn, SMOOTHING, staysOff } from './format.ts'
  import { app, saveTuning } from './store.svelte.ts'
  import { DIRECTIONS, type Calibration, type Tuning } from './types.ts'
  import Icon from './Icon.svelte'

  const settings = $derived(app.status!.settings)
  const saved = $derived(settings.state === 'ok' ? settings.calibration : null)

  // The choices as they are being changed; the saved ones until then. Reading the stick again
  // (when the window comes back to the front) keeps what is being changed, unless the saved
  // choices themselves changed.
  let draft = $state<Tuning | null>(null)
  let seen = ''
  const tuningOf = (c: Calibration): Tuning => ({
    deadzone: c.deadzone,
    strength: c.strength,
    reach: c.reach,
    smoothing: c.smoothing,
    recenter: c.recenter,
    release: c.release,
  })
  $effect(() => {
    const key = saved ? JSON.stringify(tuningOf(saved)) : ''
    if (key !== seen) {
      seen = key
      draft = saved ? tuningOf(saved) : null
    }
  })
  const changed = $derived(
    !!saved &&
      !!draft &&
      (draft.deadzone !== saved.deadzone ||
        draft.strength !== saved.strength ||
        draft.reach !== saved.reach ||
        draft.smoothing !== saved.smoothing ||
        draft.recenter !== saved.recenter ||
        draft.release !== saved.release),
  )
  const shown = $derived<Calibration | null>(saved && draft ? { ...saved, ...draft } : null)
  const map = $derived(prepare(shown))
  const bands = $derived(shown ? shown.stuck.flatMap((b, d) => (b ? [{ band: b, way: DIRECTIONS[d] }] : [])) : [])

  // ---- the gate: 0..255 drawn in a 240-unit square --------------------------------------------
  const S = 240
  const at = (raw: number) => 12 + (raw / 255) * (S - 24)

  /** The outline where the stick, as it reads, is `radius` (ONE = the edge) away from the rest
   *  point in the correction's terms: where full tilt starts, or (without a radius) the dead
   *  zone, as large each way as the correction makes it. */
  function outline(m: Map, radius?: number): string {
    const points: string[] = []
    for (let i = 0; i < 144; i++) {
      const a = (i / 144) * Math.PI * 2
      const r = radius ?? zoneAt(m, Math.round(Math.cos(a) * ONE), Math.round(Math.sin(a) * ONE))
      const nx = Math.cos(a) * r
      const ny = Math.sin(a) * r
      const x = m.cx + (nx * (nx < 0 ? m.spanL : m.spanR)) / 16 / ONE
      const y = m.cy + (ny * (ny < 0 ? m.spanU : m.spanD)) / 16 / ONE
      points.push(`${at(x).toFixed(1)},${at(y).toFixed(1)}`)
    }
    return points.join(' ')
  }

  // A reading to try: where the pointer is over the gate.
  let trying = $state<{ x: number; y: number } | null>(null)
  function tryAt(e: PointerEvent) {
    const box = (e.currentTarget as SVGElement).getBoundingClientRect()
    const raw = (v: number) => Math.round(Math.max(0, Math.min(255, ((v * S - 12) / (S - 24)) * 255)))
    trying = { x: raw((e.clientX - box.left) / box.width), y: raw((e.clientY - box.top) / box.height) }
  }
  const tried = $derived(trying ? correct(map, trying.x, trying.y) : null)

  // ---- the curves: what a game gets across each axis, through the rest point -----------------
  const C = 150
  function curve(m: Map, axis: 'x' | 'y'): string {
    const points: string[] = []
    for (let v = 0; v <= 255; v += 3) {
      const out = axis === 'x' ? correct(m, v, m.cy).x : correct(m, m.cx, v).y
      points.push(`${((v / 255) * C).toFixed(1)},${(C - (out / 255) * C).toFixed(1)}`)
    }
    return points.join(' ')
  }

  function save() {
    if (draft) void saveTuning({ ...draft })
  }
  function revert() {
    if (saved) draft = tuningOf(saved)
  }
</script>

<div class="page">
  <div class="page-head">
    <div>
      <h1 class="page-title">Stick</h1>
      <p class="page-sub">What the calibration app measured on the PSP, and how much of the correction games get.</p>
    </div>
    {#if saved}
      <button class="btn btn-ghost btn-s" disabled={!changed || app.busy} onclick={revert}>Undo changes</button>
      <button class="btn btn-primary btn-s" disabled={!changed || app.busy} onclick={save}><Icon name="check" size={14} />Save to the PSP</button>
    {/if}
  </div>

  {#if settings.state === 'missing'}
    <div class="empty">
      <Icon name="stick" size={30} stroke={1.6} />
      <strong>Not calibrated yet</strong>
      <span>Start PSP-Calibrate on the PSP (Game, Memory Stick) and choose <strong>Calibrate</strong>. It takes about two minutes.</span>
      <span>Connect the PSP again afterwards to see and adjust the result here.</span>
    </div>
  {:else if settings.state === 'bad'}
    <div class="empty">
      <Icon name="warn" size={30} stroke={1.6} />
      <strong>The settings cannot be read</strong>
      <span>{settings.reason} Until the stick is calibrated again on the PSP, the plugin leaves it as it is.</span>
    </div>
  {:else if shown && draft}
    {@const d = drift(shown)}
    <div class="grid">
      <section class="surface gate-card">
        <svg
          class="gate"
          viewBox="0 0 {S} {S}"
          role="img"
          aria-label="The stick's range, its rest point and the dead zone"
          onpointermove={tryAt}
          onpointerleave={() => (trying = null)}
        >
          <rect x="1" y="1" width={S - 2} height={S - 2} rx="18" class="field" />
          <rect
            x={at(shown.minX)}
            y={at(shown.minY)}
            width={at(shown.maxX) - at(shown.minX)}
            height={at(shown.maxY) - at(shown.minY)}
            rx="6"
            class="range"
          />
          <polygon points={outline(map, ONE)} class="tilt" />
          <polygon points={outline(map)} class="dead" />
          {#each bands as b (b.way)}
            <rect
              x={at(b.band.loX)}
              y={at(b.band.loY)}
              width={at(b.band.hiX + 1) - at(b.band.loX)}
              height={at(b.band.hiY + 1) - at(b.band.loY)}
              rx="2"
              class="band"
              class:off={!draft.release}
            ><title>Where it stays after a let-go from {b.way}</title></rect>
          {/each}
          <line x1={at(128)} y1="12" x2={at(128)} y2={S - 12} class="axis" />
          <line x1="12" y1={at(128)} x2={S - 12} y2={at(128)} class="axis" />
          <line x1={at(128)} y1={at(128)} x2={at(shown.centerX)} y2={at(shown.centerY)} class="drift" />
          <circle cx={at(shown.centerX)} cy={at(shown.centerY)} r="4.5" class="rest" />
          {#if trying && tried}
            <line x1={at(trying.x)} y1={at(trying.y)} x2={at(tried.x)} y2={at(tried.y)} class="move" />
            <circle cx={at(trying.x)} cy={at(trying.y)} r="6" class="reading" />
            <circle cx={at(tried.x)} cy={at(tried.y)} r="5" class="got" />
          {/if}
        </svg>
        <div class="legend">
          {#if trying && tried}
            <span>Stick <b>{trying.x}, {trying.y}</b></span>
            <span class="accent">Games get <b>{tried.x}, {tried.y}</b>{tried.dead ? ' (dead zone)' : ''}</span>
          {:else}
            <span><i class="key rest"></i>Rest point {shown.centerX}, {shown.centerY}</span>
            <span><i class="key dead"></i>Dead zone</span>
            {#if bands.length}<span><i class="key band"></i>Stays after a let-go</span>{/if}
            <span><i class="key tilt"></i>Full tilt</span>
          {/if}
        </div>
      </section>

      <section class="surface facts">
        <h2>Measured {measuredOn(shown.date) ? `on ${measuredOn(shown.date)}` : 'on the PSP'}</h2>
        <dl>
          <dt>Rest point</dt>
          <dd>{shown.centerX}, {shown.centerY} <span class="muted">({d.total}% off centre)</span></dd>
          <dt>Range</dt>
          <dd>{shown.minX}–{shown.maxX} across, {shown.minY}–{shown.maxY} down</dd>
          {#if shown.format === 1}
            <dt>Settles within</dt>
            <dd>{shown.restSpread} steps of itself</dd>
          {:else}
            <dt>Wiggles at rest</dt>
            <dd>{shown.jitter} {shown.jitter === 1 ? 'step' : 'steps'} each way</dd>
            <dt>Stays off</dt>
            <dd>{staysOff(shown)}</dd>
          {/if}
        </dl>
        {#if shown.format === 1}
          <p class="note small">
            Measured by version 0.1.0. Calibrate again on the PSP for a dead zone that fits each direction and for the
            let-go detection.
          </p>
        {:else if bands.length}
          <p class="muted small">
            A stick that stays this far off after being let go is worn or dirty inside. The correction hides it in games;
            a new analog stick (an inexpensive part for the PSP-3000) is the lasting fix.
          </p>
        {/if}
        <p class="muted small">To measure again, start PSP-Calibrate on the PSP and choose Calibrate.</p>
      </section>
    </div>

    <h2 class="section-title">Correction</h2>
    <div class="rows surface tuning">
      <div class="row">
        <div class="what">
          {#if shown.format === 1}
            <strong>Dead zone <b class="value">{draft.deadzone}%</b></strong>
            <span class="muted">Around the rest point the stick reads as centred. Larger stops more drift; smaller keeps small moves.</span>
          {:else}
            <strong>Dead zone <b class="value">+{draft.deadzone}%</b></strong>
            <span class="muted">
              How much further than where the stick came back to it still reads as centred. Larger stops more drift;
              smaller keeps small moves.
            </span>
          {/if}
        </div>
        <input type="range" min="0" max="50" step="1" bind:value={draft.deadzone} aria-label="Dead zone" />
      </div>
      <div class="row">
        <div class="what">
          <strong>Strength <b class="value">{draft.strength}%</b></strong>
          <span class="muted">How much of the correction games get. At 0% they get the stick exactly as it is.</span>
        </div>
        <input type="range" min="0" max="100" step="5" bind:value={draft.strength} aria-label="Strength" />
      </div>
      <div class="row">
        <div class="what">
          <strong>Reach <b class="value">{draft.reach}%</b></strong>
          <span class="muted">Full tilt at this part of the measured range. Lower it if the stick no longer reaches its edge.</span>
        </div>
        <input type="range" min="50" max="100" step="1" bind:value={draft.reach} aria-label="Reach" />
      </div>
      <div class="row">
        <div class="what">
          <strong>Smoothing</strong>
          <span class="muted">Holds the stick steady through tiny flickers. It never slows down a real move.</span>
        </div>
        <div class="segments" role="group" aria-label="Smoothing">
          {#each SMOOTHING as name, i (name)}
            <button aria-pressed={draft.smoothing === i} onclick={() => (draft!.smoothing = i)}>{name}</button>
          {/each}
        </div>
      </div>
      {#if shown.format !== 1}
        <div class="row">
          <div class="what">
            <strong>Let-go detection</strong>
            <span class="muted">
              {#if bands.length}
                Pushed to the edge and let go, the stick lands in an amber box in the drawing and stays there; it then
                reads as centred until it is moved out. Easing it into the box, or holding it there, comes through as it is; only a
                quick move from the edge that stops right in the box reads as let go too.
              {:else}
                The calibration found no side where the stick stays off after being let go, so this changes nothing.
              {/if}
            </span>
          </div>
          <button class="switch" role="switch" aria-checked={draft.release} aria-label="Let-go detection" onclick={() => (draft!.release = !draft!.release)}></button>
        </div>
      {/if}
      <div class="row">
        <div class="what">
          <strong>Re-centre in games</strong>
          <span class="muted">
            In a game, hold L + R + △ for 2 seconds with the stick let go, and the rest point is measured again until
            the game is closed.
          </span>
        </div>
        <button class="switch" role="switch" aria-checked={draft.recenter} aria-label="Re-centre in games" onclick={() => (draft!.recenter = !draft!.recenter)}></button>
      </div>
    </div>

    <h2 class="section-title">What games get</h2>
    <div class="curves">
      {#each [{ axis: 'x', name: 'Left to right' }, { axis: 'y', name: 'Up to down' }] as c (c.axis)}
        <figure class="surface">
          <svg viewBox="-6 -6 {C + 12} {C + 12}" role="img" aria-label="{c.name}: the stick as it reads against what games get">
            <rect x="0" y="0" width={C} height={C} class="plot" />
            <line x1="0" y1={C} x2={C} y2="0" class="plain" />
            <line x1="0" y1={C / 2} x2={C} y2={C / 2} class="axis" />
            <line x1={((c.axis === 'x' ? map.cx : map.cy) / 255) * C} y1="0" x2={((c.axis === 'x' ? map.cx : map.cy) / 255) * C} y2={C} class="rest-line" />
            <polyline points={curve(map, c.axis as 'x' | 'y')} class="out" />
          </svg>
          <figcaption><strong>{c.name}</strong><span class="muted">Across: the stick. Up: what games get. Dashed: left as it is.</span></figcaption>
        </figure>
      {/each}
    </div>
  {/if}
</div>

<style>
  .page-head .btn {
    flex: none;
  }
  .grid {
    display: grid;
    grid-template-columns: minmax(0, 1fr) minmax(0, 1fr);
    gap: 16px;
  }
  .gate-card {
    display: grid;
    justify-items: center;
    gap: 10px;
    padding: 18px;
  }
  .gate {
    width: min(100%, 280px);
    cursor: crosshair;
    touch-action: none;
  }
  .field {
    fill: var(--ink-1);
    stroke: var(--line);
  }
  .range {
    fill: none;
    stroke: rgb(255 255 255 / 0.22);
    stroke-dasharray: 3 4;
  }
  .tilt {
    fill: rgb(255 255 255 / 0.03);
    stroke: rgb(255 255 255 / 0.35);
    stroke-width: 1.2;
  }
  .dead {
    fill: color-mix(in oklab, var(--accent), transparent 70%);
    stroke: var(--accent);
    stroke-width: 1.2;
  }
  .axis {
    stroke: rgb(255 255 255 / 0.1);
  }
  .drift {
    stroke: var(--text-3);
    stroke-dasharray: 2 3;
  }
  .rest {
    fill: var(--ink-0);
    stroke: var(--text);
    stroke-width: 2;
  }
  .reading {
    fill: none;
    stroke: var(--text-2);
    stroke-width: 2;
  }
  .got {
    fill: var(--accent);
  }
  .move {
    stroke: var(--accent);
    stroke-opacity: 0.6;
  }
  .legend {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    gap: 6px 16px;
    min-height: 20px;
    color: var(--text-3);
    font-size: 12.5px;
  }
  .legend b {
    color: var(--text);
    font-weight: 600;
  }
  .legend .accent,
  .legend .accent b {
    color: var(--accent);
  }
  .key {
    display: inline-block;
    width: 10px;
    height: 10px;
    margin-right: 6px;
    border-radius: 50%;
    vertical-align: -1px;
  }
  .key.rest {
    border: 2px solid var(--text);
  }
  .key.dead {
    border: 1px solid var(--accent);
    background: color-mix(in oklab, var(--accent), transparent 70%);
  }
  .key.tilt {
    border: 1px solid rgb(255 255 255 / 0.35);
  }
  .key.band {
    border-radius: 2px;
    border: 1px solid var(--accent);
    background: color-mix(in oklab, var(--accent), transparent 45%);
  }
  .band {
    fill: color-mix(in oklab, var(--accent), transparent 45%);
    stroke: var(--accent);
    stroke-width: 1.2;
  }
  .band.off {
    fill: none;
    stroke-dasharray: 3 3;
    stroke-opacity: 0.6;
  }
  .note {
    margin-bottom: 8px;
    color: var(--warn);
  }

  .facts {
    padding: 20px 22px;
  }
  .facts h2 {
    font-size: 16px;
  }
  dl {
    display: grid;
    grid-template-columns: auto minmax(0, 1fr);
    gap: 10px 18px;
    margin: 16px 0;
  }
  dt {
    color: var(--text-3);
  }
  dd {
    font-variant-numeric: tabular-nums;
  }
  .small {
    font-size: 13px;
  }
  .facts p + p {
    margin-top: 8px;
  }

  .tuning .row {
    gap: 24px;
    padding: 14px 18px;
  }
  .tuning .what {
    display: grid;
    flex: 1;
    gap: 3px;
    min-width: 0;
  }
  .tuning .what strong {
    font-weight: 600;
  }
  .tuning .what .muted {
    font-size: 13px;
  }
  .value {
    margin-left: 8px;
    color: var(--accent);
    font-weight: 650;
    font-variant-numeric: tabular-nums;
  }
  .tuning input[type='range'] {
    flex: none;
    width: 220px;
  }

  .curves {
    display: grid;
    grid-template-columns: repeat(2, minmax(0, 1fr));
    gap: 16px;
  }
  figure {
    display: grid;
    grid-template-columns: 150px minmax(0, 1fr);
    align-items: center;
    gap: 18px;
    margin: 0;
    padding: 16px;
  }
  figcaption {
    display: grid;
    gap: 4px;
    font-size: 13px;
  }
  .plot {
    fill: var(--ink-1);
    stroke: var(--line);
  }
  .plain {
    stroke: rgb(255 255 255 / 0.25);
    stroke-dasharray: 3 4;
  }
  .rest-line {
    stroke: var(--text-3);
    stroke-dasharray: 2 3;
  }
  .out {
    fill: none;
    stroke: var(--accent);
    stroke-width: 2;
    stroke-linejoin: round;
  }
  @container (max-width: 760px) {
    .grid,
    .curves {
      grid-template-columns: minmax(0, 1fr);
    }
  }
</style>
