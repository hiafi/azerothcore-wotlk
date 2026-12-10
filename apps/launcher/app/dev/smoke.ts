// Smoke test: starts the BUILT app (out/) against the local mock server and drives the UI over the Chrome DevTools
// protocol: login, patch pass, resume after a cut connection, Play (fake Wow.exe), settings, register, change
// password, self-update. Never contacts the real server. Run `npm run build` first.
import { spawn } from 'node:child_process';
import type { ChildProcess } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { makeFakeWow } from './make-fake-wow';
import { makeSamplePatchRoot, startMock } from './mock-server';

const appDir = path.resolve(__dirname, '..');
const shotsDir = process.env['SMOKE_SHOTS'] ?? path.join(appDir, 'smoke-out', 'screens');
const results: string[] = [];
let failed = 0;

function check(name: string, ok: boolean, detail = ''): void {
  results.push(`[smoke] ${ok ? 'PASS' : 'FAIL'} ${name}${detail ? ` (${detail})` : ''}`);
  console.log(results[results.length - 1]);
  if (!ok) failed++;
}

const sleep = (ms: number) => new Promise((r) => setTimeout(r, ms));
const exists = (p: string) =>
  fs
    .stat(p)
    .then(() => true)
    .catch(() => false);

class Cdp {
  private id = 0;
  private pending = new Map<number, { resolve: (v: unknown) => void; reject: (e: Error) => void }>();
  private constructor(private ws: WebSocket) {
    ws.addEventListener('message', (ev) => {
      const msg = JSON.parse(String(ev.data)) as { id?: number; result?: unknown; error?: { message: string } };
      if (msg.id !== undefined) {
        const p = this.pending.get(msg.id);
        this.pending.delete(msg.id);
        if (msg.error) p?.reject(new Error(msg.error.message));
        else p?.resolve(msg.result);
      }
    });
  }
  static async connect(url: string): Promise<Cdp> {
    const ws = new WebSocket(url);
    await new Promise<void>((resolve, reject) => {
      ws.addEventListener('open', () => resolve());
      ws.addEventListener('error', () => reject(new Error('CDP connect failed')));
    });
    return new Cdp(ws);
  }
  send<T = unknown>(method: string, params: Record<string, unknown> = {}): Promise<T> {
    const id = ++this.id;
    return new Promise<T>((resolve, reject) => {
      this.pending.set(id, { resolve: resolve as (v: unknown) => void, reject });
      this.ws.send(JSON.stringify({ id, method, params }));
    });
  }
  async evaluate<T = unknown>(expression: string): Promise<T> {
    const r = await this.send<{ result: { value: T }; exceptionDetails?: { text: string } }>('Runtime.evaluate', {
      expression,
      awaitPromise: true,
      returnByValue: true,
    });
    if (r.exceptionDetails) throw new Error(`evaluate failed: ${r.exceptionDetails.text} in ${expression}`);
    return r.result.value;
  }
  close(): void {
    this.ws.close();
  }
}

async function getTargetUrl(port: number): Promise<string> {
  for (let i = 0; i < 100; i++) {
    try {
      const res = await fetch(`http://127.0.0.1:${port}/json`);
      const list = (await res.json()) as { type: string; webSocketDebuggerUrl: string; url: string }[];
      const page = list.find((t) => t.type === 'page');
      if (page) return page.webSocketDebuggerUrl;
    } catch {
      // not up yet
    }
    await sleep(200);
  }
  throw new Error('DevTools endpoint did not come up');
}

async function main(): Promise<void> {
  const work = await fs.mkdtemp(path.join(os.tmpdir(), 'launcher-smoke-'));
  const patchRoot = path.join(work, 'patch-root');
  const wowDir = path.join(work, 'wow');
  const exeDir = path.join(work, 'exe');
  const userData = path.join(work, 'userdata');
  await fs.mkdir(shotsDir, { recursive: true });
  await makeSamplePatchRoot(patchRoot);
  await makeFakeWow(wowDir);
  // A stale file the manifest knows with different content, to prove a replace works.
  await fs.writeFile(path.join(wowDir, 'dbc-Spell-old'), 'x');
  await fs.mkdir(path.join(wowDir, 'dbc'), { recursive: true });
  await fs.writeFile(path.join(wowDir, 'dbc', 'Spell.dbc'), 'old spell data');

  // Self-update fixtures: the "running" exe (old) and the one the feed offers (new).
  await fs.mkdir(exeDir, { recursive: true });
  const oldExe = path.join(exeDir, 'Launcher.exe');
  await fs.writeFile(oldExe, '#!/bin/sh\necho old\n', { mode: 0o755 });
  await fs.mkdir(path.join(patchRoot, 'launcher'), { recursive: true });
  await fs.writeFile(
    path.join(patchRoot, 'launcher', 'Launcher.exe'),
    `#!/bin/sh\necho "relaunched with $@" > "${exeDir}/relaunched.txt"\n`,
    { mode: 0o755 },
  );

  const mock = await startMock({ root: patchRoot, dropOnceAt: 1024 * 1024, feedVersion: '9.9.9' });
  const debugPort = 9300 + Math.floor(Math.random() * 500);
  const electronPath = (await import('electron')).default as unknown as string;
  const env: NodeJS.ProcessEnv = {
    ...process.env,
    LAUNCHER_SERVER: mock.url,
    LAUNCHER_WOW_DIR: wowDir,
    LAUNCHER_DEV_PORTABLE_FILE: oldExe,
  };
  delete env['ELECTRON_RUN_AS_NODE'];
  const args = [
    '.',
    `--remote-debugging-port=${debugPort}`,
    `--user-data-dir=${userData}`,
    '--ozone-platform=headless',
    '--disable-gpu',
  ];
  // The Chromium sandbox helper is not setuid-root on dev boxes; the app itself still sets webPreferences.sandbox.
  args.push('--no-sandbox');
  const child: ChildProcess = spawn(electronPath, args, { cwd: appDir, env, stdio: ['ignore', 'pipe', 'pipe'] });
  let childOut = '';
  child.stdout?.on('data', (d) => (childOut += d));
  child.stderr?.on('data', (d) => (childOut += d));
  let exited = false;
  child.on('exit', () => (exited = true));

  let cdp: Cdp | null = null;
  const shot = async (name: string) => {
    if (!cdp) return;
    await cdp.send('Emulation.setDeviceMetricsOverride', {
      width: 1000,
      height: 600,
      deviceScaleFactor: 1,
      mobile: false,
    });
    const r = await cdp.send<{ data: string }>('Page.captureScreenshot', { format: 'png' });
    await fs.writeFile(path.join(shotsDir, `${name}.png`), Buffer.from(r.data, 'base64'));
  };
  const waitFor = async (expr: string, what: string, timeout = 20000): Promise<boolean> => {
    const end = Date.now() + timeout;
    while (Date.now() < end) {
      try {
        if (await cdp!.evaluate<boolean>(`Boolean(${expr})`)) return true;
      } catch {
        // page may be reloading
      }
      await sleep(150);
    }
    check(`wait: ${what}`, false, 'timed out');
    return false;
  };
  const text = () => cdp!.evaluate<string>('document.body.innerText');
  const setField = (label: string, value: string) =>
    cdp!.evaluate(`(() => {
      const l = [...document.querySelectorAll('label.field')].find((x) => x.textContent.trim().startsWith(${JSON.stringify(label)}));
      const i = l.querySelector('input');
      Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(i, ${JSON.stringify(value)});
      i.dispatchEvent(new Event('input', { bubbles: true }));
      return true;
    })()`);
  const click = (label: string) =>
    cdp!.evaluate(`(() => {
      const b = [...document.querySelectorAll('button')].find((x) => x.textContent.trim().startsWith(${JSON.stringify(label)}));
      if (!b) throw new Error('no button ' + ${JSON.stringify(label)});
      b.click();
      return true;
    })()`);
  const hasButton = (label: string) =>
    `[...document.querySelectorAll('button')].some((x) => x.textContent.trim().startsWith(${JSON.stringify(label)}) && !x.disabled)`;

  try {
    cdp = await Cdp.connect(await getTargetUrl(debugPort));
    await cdp.send('Runtime.enable');
    await cdp.send('Page.enable');

    // --- bridge and hardening -------------------------------------------------------------------------------------
    await waitFor("document.querySelector('form.card')", 'login form');
    await shot('01-login');
    const hard = await cdp.evaluate<Record<string, unknown>>(`({
      require: typeof window.require, process: typeof window.process, buffer: typeof window.Buffer,
      launcher: typeof window.launcher, ipc: typeof window.ipcRenderer,
      keys: Object.keys(window.launcher || {}).sort(),
      csp: document.querySelector('meta[http-equiv="Content-Security-Policy"]')?.content || '',
    })`);
    check(
      'renderer has no require/process/Buffer/ipcRenderer',
      hard['require'] === 'undefined' &&
        hard['process'] === 'undefined' &&
        hard['buffer'] === 'undefined' &&
        hard['ipc'] === 'undefined',
    );
    check(
      'window.launcher exposes only the typed API',
      hard['launcher'] === 'object' &&
        !(hard['keys'] as string[]).includes('ipcRenderer') &&
        (hard['keys'] as string[]).includes('runPatch'),
      (hard['keys'] as string[]).length + ' methods',
    );
    check(
      'strict CSP meta present',
      String(hard['csp']).includes("default-src 'none'") && String(hard['csp']).includes("connect-src 'none'"),
    );
    const popup = await cdp.evaluate<boolean>(
      `(() => { const w = window.open('https://example.org'); return w === null; })()`,
    );
    check('window.open is denied', popup);
    const blocked = await cdp.evaluate<string>(`fetch('http://127.0.0.1:1/x').then(() => 'allowed', () => 'blocked')`);
    check('CSP blocks renderer network access', blocked === 'blocked');

    // --- login: bad, then good -----------------------------------------------------------------------------------
    await setField('Username', 'test');
    await setField('Password', 'wrong-password');
    await click('Log in');
    await waitFor("document.querySelector('.err')", 'login error');
    check('wrong password shows the API error', (await text()).includes('Invalid username or password'));
    await shot('02-login-error');
    await setField('Password', 'password');
    await click('Log in');
    await waitFor("document.querySelector('.home')", 'home screen');
    check('login reaches the home screen', (await text()).includes('TEST'));

    // --- self-update banner (feed offers 9.9.9) ------------------------------------------------------------------
    const bannerOk = await waitFor("document.querySelector('.banner.ok')", 'update banner', 20000);
    check(
      'self-update downloaded and verified (banner)',
      bannerOk,
      bannerOk ? await cdp.evaluate<string>("document.querySelector('.banner').innerText") : '',
    );
    check('.new exists beside the exe', await exists(`${oldExe}.new`));

    // --- patch pass ----------------------------------------------------------------------------------------------
    await waitFor(hasButton('Update'), 'Update button');
    const updateLabel = await cdp.evaluate<string>("document.querySelector('button.play').innerText");
    check('check pass offers an Update with a size', /^Update \(/.test(updateLabel), updateLabel);
    check(
      'status panel shows realms and news',
      (await text()).includes('Classic') && (await text()).includes('Welcome'),
    );
    check('WoW folder defaulted to the exe folder (no picker)', !(await text()).includes('Select WoW folder'));
    await shot('03-home-update');
    check('check pass changed nothing on disk', !(await exists(path.join(wowDir, 'Data', 'patch-Z.mpq'))));
    await click('Update');
    await waitFor("document.querySelector('.bar-fill') && document.body.innerText.includes('/')", 'progress');
    await sleep(300);
    await shot('04-home-downloading');
    await waitFor(hasButton('Play'), 'Play button after update', 60000);
    check('update finished, Play is offered', true);
    await shot('05-home-ready');
    check(
      'big file was cut once and resumed',
      mock.log.some((l) => l.startsWith('cutting ')) &&
        mock.log.some((l) => /Data\/patch-Z\.mpq \[bytes=\d+-\]/.test(l)),
    );
    check('stale dbc file replaced', (await fs.readFile(path.join(wowDir, 'dbc', 'Spell.dbc'))).length === 150_000);
    check(
      'addon with a space in its path installed',
      await exists(path.join(wowDir, 'Interface', 'AddOns', 'My Addon', 'My Addon.toc')),
    );
    check('manifest entries under launcher/ are not installed', !(await exists(path.join(wowDir, 'launcher'))));
    check('no .part files left', !(await fs.readdir(path.join(wowDir, 'Data'))).some((f) => f.includes('.part')));

    // Headless screenshots hang once the window is minimized, so keep the launcher open after starting the game.
    check(
      'after-launch setting can be changed',
      await cdp.evaluate<boolean>(
        "window.launcher.setAfterLaunch('stay').then((r) => r.ok && r.data.afterLaunch === 'stay')",
      ),
    );

    // --- Play ----------------------------------------------------------------------------------------------------
    check('Cache exists before launch', await exists(path.join(wowDir, 'Cache', 'WDB', 'enUS', 'itemcache.wdb')));
    await click('Play');
    const started = path.join(wowDir, 'wow-started.txt');
    for (let i = 0; i < 40 && !(await exists(started)); i++) await sleep(150);
    check(
      'Wow.exe was started from the game folder',
      await exists(started),
      (await exists(started)) ? (await fs.readFile(started, 'utf8')).trim() : '',
    );
    check(
      'realmlist.wtf points at the server',
      (await fs.readFile(path.join(wowDir, 'Data', 'enUS', 'realmlist.wtf'), 'utf8')) === 'set realmlist 127.0.0.1\r\n',
    );
    check(
      'SET realmlist removed from Config.wtf, rest kept',
      (await fs.readFile(path.join(wowDir, 'WTF', 'Config.wtf'), 'utf8')) ===
        'SET locale "enUS"\nSET gxResolution "1920x1080"\n',
    );
    check('Cache folder wiped on launch', !(await exists(path.join(wowDir, 'Cache'))));
    await shot('06-after-play');

    // --- settings -------------------------------------------------------------------------------------------------
    await waitFor(hasButton('Settings'), 'Settings link');
    await click('Settings');
    await waitFor("document.querySelector('.settings')", 'settings screen');
    check('settings show the exe-folder default', (await text()).includes('Using the folder this launcher is in'));
    await shot('07-settings');
    await click('Verify files');
    await waitFor("document.body.innerText.includes('Checked ')", 'verify result');
    check('verify files runs a full check', (await text()).includes('repaired 0'));
    await setField('Current password', 'password');
    await setField('New password', 'newpass1');
    await setField('Repeat new password', 'newpass1');
    await click('Change password');
    await waitFor("document.body.innerText.includes('Password changed')", 'password change');
    check('change password round trip', true);
    await shot('08-password-changed');
    await click('Log out');
    await waitFor("document.querySelector('form.card')", 'login after logout');
    check('log out returns to login and revokes the token', mock.log.includes('POST /api/logout'));

    // --- register -------------------------------------------------------------------------------------------------
    await click('Register with an invite code');
    await waitFor("document.querySelector('form.card h1')?.innerText === 'Create account'", 'register screen');
    await setField('Invite code', 'BAD-CODE');
    await setField('Username', 'Newbie');
    await setField('Password', 'secret12');
    await setField('Repeat password', 'secret12');
    await click('Create account');
    await waitFor("document.querySelector('.err')", 'invite error');
    check('bad invite code shows the API error', (await text()).includes('invite code is not valid'));
    await shot('09-register-error');
    await setField('Invite code', 'WELCOME-TEST');
    await click('Create account');
    await waitFor("document.querySelector('.home')", 'home after register');
    check('register with an invite code logs in', (await text()).includes('NEWBIE'));

    // --- self-update install --------------------------------------------------------------------------------------
    await click('Restart to update');
    for (let i = 0; i < 60 && !exited; i++) await sleep(150);
    check('app quit to apply the update', exited);
    if (!exited) {
      const banner = await cdp.evaluate<string>("document.querySelector('.banner')?.innerText ?? ''").catch(() => '');
      console.log(`banner after click: ${JSON.stringify(banner)}\n${childOut.slice(-1500)}`);
    }
    const relaunched = path.join(exeDir, 'relaunched.txt');
    for (let i = 0; i < 40 && !(await exists(relaunched)); i++) await sleep(150);
    check(
      'new exe was relaunched with --after-update',
      (await exists(relaunched)) && (await fs.readFile(relaunched, 'utf8')).includes('--after-update'),
    );
    check(
      'exe swapped (.old kept, .new gone)',
      (await exists(`${oldExe}.old`)) &&
        !(await exists(`${oldExe}.new`)) &&
        (await fs.readFile(oldExe, 'utf8')).includes('relaunched'),
    );
  } catch (e) {
    check('smoke run completed', false, (e as Error).message);
    if (cdp) await shot('zz-failure').catch(() => undefined);
    console.log('--- app output ---\n' + childOut.slice(-3000));
  } finally {
    cdp?.close();
    child.kill('SIGKILL');
    await mock.close();
    await fs.rm(work, { recursive: true, force: true });
  }

  console.log(
    failed === 0 ? `[smoke] ALL OK (${results.length} checks)` : `[smoke] ${failed} FAILED of ${results.length}`,
  );
  process.exit(failed === 0 ? 0 : 1);
}

void main();
