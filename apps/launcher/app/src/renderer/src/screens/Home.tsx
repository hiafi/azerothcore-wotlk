import { useEffect, useRef, useState } from 'react';
import type { AuthState, ErrorView, Settings, StatusView } from '../../../shared/types';
import { NewsPanel } from '../components/NewsPanel';
import { ProgressPanel } from '../components/ProgressPanel';
import { RealmList } from '../components/RealmList';
import { formatBytes } from '../format';
import { usePatch } from '../usePatch';

interface Props {
  auth: AuthState;
  settings: Settings | null;
  onSettingsChanged: (s: Settings) => void;
  onSessionError: (e: ErrorView) => void;
  onOpenSettings: () => void;
}

export function Home({ auth, settings, onSettingsChanged, onSessionError, onOpenSettings }: Props) {
  const [status, setStatus] = useState<StatusView | null>(null);
  const [statusFailed, setStatusFailed] = useState(false);
  const [folderError, setFolderError] = useState<string | null>(null);
  const patch = usePatch(true, onSessionError);
  const checkedFor = useRef<string | null>(null);

  useEffect(() => {
    let alive = true;
    const load = () => {
      void window.launcher.getStatus().then((res) => {
        if (!alive) return;
        if (res.ok) {
          setStatus(res.data);
          setStatusFailed(false);
        } else setStatusFailed(true);
      });
    };
    load();
    const t = setInterval(load, 60000);
    return () => {
      alive = false;
      clearInterval(t);
    };
  }, []);

  // A check-only pass whenever the folder becomes valid or changes.
  const folder = settings?.wowFolderValid ? settings.wowFolder : null;
  const check = patch.check;
  useEffect(() => {
    if (folder && checkedFor.current !== folder) {
      checkedFor.current = folder;
      void check();
    }
  }, [folder, check]);

  const pickFolder = async () => {
    setFolderError(null);
    const res = await window.launcher.pickWowFolder();
    if (res.ok) onSettingsChanged(res.data);
    else setFolderError(res.error.message);
  };

  const working = patch.stage === 'working';
  const checking = patch.stage === 'checking';

  let label = 'Play';
  let action: () => void = () => void patch.run('play');
  let disabled = false;
  if (!folder) {
    label = 'Select WoW folder';
    action = () => void pickFolder();
  } else if (checking) {
    label = 'Checking...';
    disabled = true;
  } else if (working) {
    label = 'Working...';
    disabled = true;
  } else if (patch.stage === 'needs-update') {
    label = patch.pendingBytes > 0 ? `Update (${formatBytes(patch.pendingBytes)})` : 'Update';
    action = () => void patch.run('update');
  } else if (patch.stage === 'idle') {
    label = 'Check for updates';
    action = () => void patch.check();
  }

  const idleText = !folder
    ? settings?.wowFolder
      ? 'The saved WoW folder no longer has Wow.exe.'
      : 'Choose the folder where WoW is installed.'
    : patch.stage === 'ready'
      ? 'Your game is up to date.'
      : 'Ready.';

  return (
    <div className="home">
      <div className="home-top">
        <NewsPanel status={status} />
        <aside className="side">
          <section className="panel account">
            <h2>Account</h2>
            <p className="who">{auth.account?.username}</p>
            <button className="link" onClick={onOpenSettings} disabled={working}>
              Settings
            </button>
          </section>
          <RealmList status={status} failed={statusFailed} />
        </aside>
      </div>
      <div className="home-bottom">
        <ProgressPanel progress={working || checking ? patch.progress : null} idleText={idleText} />
        {(patch.error || folderError) && (
          <p className="err" role="alert">
            {patch.error ?? folderError}
          </p>
        )}
        {patch.notes.map((n) => (
          <p className="muted" key={n}>
            {n}
          </p>
        ))}
        <div className="actions">
          {(working || checking) && (
            <button className="secondary" onClick={patch.cancel}>
              Cancel
            </button>
          )}
          {!auth.secureStorage && <span className="muted tiny">Login is not remembered on this system.</span>}
          <button className="play" disabled={disabled} onClick={action}>
            {label}
          </button>
        </div>
      </div>
    </div>
  );
}
