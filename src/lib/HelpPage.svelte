<script lang="ts">
  // How it works and what to do if something goes wrong; readable without a PSP connected.
  import { showIn } from './format.ts'
  import { app, showBackups } from './store.svelte.ts'
</script>

<div class="page help">
  <div class="page-head">
    <div>
      <h1 class="page-title">Help</h1>
      <p class="page-sub">How PSP-Calibrate fixes the stick, and how to undo it.</p>
    </div>
  </div>

  <section class="surface">
    <h2>How it works</h2>
    <p>
      A worn analog stick no longer comes back to the middle when it is let go, so games see a push that is not
      there: the character walks by itself, the camera turns. PSP-Calibrate measures where this PSP's stick really
      rests, how far it reaches, and where it comes to rest when it is let go from each side, and a small plugin
      corrects every reading before a game sees it: the rest point becomes the middle, a dead zone around it (as
      large each way as the stick needs) reads as let go, and the full range is stretched back to the edges. The PSP
      does this by itself; once it is set up, it needs no cable and no computer.
    </p>
    <p>
      Some sticks, let go from a side, stay well off the middle and wiggle there until they are nudged. For those, the
      plugin learns where the stick stays from each such side, and reads it as let go when it lands there straight
      after being pushed to that edge and let go. Easing the stick there, or holding it there, comes through as it is.
      The one thing it gets wrong: a quick flick from the edge that stops exactly where the stick would stay reads as
      let go too.
    </p>
    <p>
      A stick that stays far off the middle after being let go is worn or dirty inside. The correction hides it in games,
      but a new analog stick, an inexpensive part for the PSP-3000, is the lasting fix.
    </p>
  </section>

  <section class="surface">
    <h2>Calibrating on the PSP</h2>
    <ol>
      <li>Start <strong>PSP-Calibrate</strong> on the PSP (Game, Memory Stick) and choose <strong>Calibrate</strong>.</li>
      <li><strong>Let go of the stick</strong> and keep the PSP still for a moment while the rest point is measured.</li>
      <li><strong>Turn it round</strong>: push it to the edge and turn it slowly round, three times, then press ✕.</li>
      <li>
        <strong>Let go from every side</strong>: push the stick all the way in the direction shown and let go,
        twice from each of the eight directions (four times from a side where it stays off). Wherever it stops counts,
        even far from the middle. △ leaves this step out (the dead zone is then a little larger, and nothing is learned
        about where it stays off).
      </li>
      <li>
        Try the stick: the amber dot is what games will get, and an amber box is where the stick stays after a let-go.
        Left and right change the dead zone; ✕ saves.
      </li>
    </ol>
    <p class="muted">The plugin reads the calibration when a game starts, so it is used from the next game on.</p>
  </section>

  <section class="surface">
    <h2>In a game</h2>
    <ul>
      <li><strong>To start one game without the correction</strong>, hold L while it starts.</li>
      <li>
        <strong>When the stick stays off after a let-go</strong> and the game still reads it as pushed, nudge it back to
        the middle. If it happens often, calibrate again: the let-go step learns where it stays.
      </li>
      <li>
        <strong>To re-centre</strong> when the stick has settled somewhere new, hold L + R + △ for 2 seconds with the
        stick let go. The new rest point is used until the game is closed (it can be switched off on the Stick page).
      </li>
    </ul>
  </section>

  <section class="surface">
    <h2>If something goes wrong</h2>
    <ul>
      <li>
        The plugin never keeps a game from starting: if its settings are missing or damaged, or the PSP's system is
        not as it expects, it leaves the stick exactly as it is.
      </li>
      <li><strong>Hold START while a game starts</strong> and ARK-4 starts it without any plugins.</li>
      <li>
        <strong>ARK-4's plugin manager</strong> switches any plugin off without a computer: on the home screen, or in
        ARK-4's recovery menu (hold R while switching the PSP on).
      </li>
      <li>From this app: <strong>Switch off</strong> or <strong>Remove</strong>, on the Overview.</li>
    </ul>
  </section>

  <section class="surface">
    <h2>On the memory stick</h2>
    <table>
      <tbody>
        <tr><td><code>SEPLUGINS/calibrate/calibrate.prx</code></td><td>The plugin</td></tr>
        <tr><td><code>SEPLUGINS/calibrate/settings.txt</code></td><td>The calibration, written by the calibration app (a text file)</td></tr>
        <tr><td><code>PSP/GAME/Calibrate/EBOOT.PBP</code></td><td>The calibration app</td></tr>
        <tr><td><code>SEPLUGINS/PLUGINS.TXT</code></td><td>ARK-4's plugin list: one line switches the plugin on for games, another for the home screen</td></tr>
      </tbody>
    </table>
    <p class="muted">
      With PRO or ME custom firmware the plugin's lines are in <code>seplugins/game.txt</code> and
      <code>vsh.txt</code> instead. Nothing else on the memory stick is changed, and every file this app changes or
      deletes is copied to this computer first.
    </p>
    <p class="muted">
      Before version 0.3.0 this was PSP-Recalibrate, with <code>SEPLUGINS/recalibrate/recalibrate.prx</code> and
      <code>PSP/GAME/Recalibrate</code>. A PSP set up then keeps working as it is, and <strong>Update the PSP</strong>
      on the Overview moves it over: the calibration and the plugin's lines are kept.
    </p>
    <p class="backups">
      <code class="clip">{app.backups}</code>
      <button class="btn btn-ghost btn-s" onclick={showBackups}>{showIn(app.fileManager)}</button>
    </p>
  </section>
</div>

<style>
  .help section {
    margin-bottom: 14px;
    padding: 20px 24px;
  }
  h2 {
    margin-bottom: 10px;
    font-size: 16px;
  }
  p,
  li {
    color: var(--text-2);
    line-height: 1.6;
  }
  p + p {
    margin-top: 10px;
  }
  ol,
  ul {
    display: grid;
    gap: 8px;
    margin: 0 0 10px;
    padding-left: 22px;
  }
  li strong {
    color: var(--text);
    font-weight: 600;
  }
  table {
    width: 100%;
    margin-bottom: 12px;
    border-collapse: collapse;
  }
  td {
    padding: 8px 0;
    border-bottom: 1px solid var(--line);
    color: var(--text-2);
    vertical-align: top;
  }
  td:first-child {
    width: 46%;
    padding-right: 16px;
  }
  .backups {
    display: flex;
    align-items: center;
    gap: 12px;
  }
  .backups code {
    flex: 1;
    min-width: 0;
  }
</style>
