import { useState } from 'react';
import type { UpdaterState } from '../../../shared/types';

interface Props {
  state: UpdaterState | null;
}

/** Self-update status: downloading, ready to restart, or why it cannot run. */
export function UpdateBanner({ state }: Props) {
  const [err, setErr] = useState<string | null>(null);
  if (!state) return null;
  if (state.phase === 'downloading') {
    return (
      <div className="banner">
        Downloading launcher update {state.newVersion}... {Math.round((state.progress ?? 0) * 100)}%
      </div>
    );
  }
  if (state.phase === 'ready') {
    return (
      <div className="banner ok">
        <span>Launcher update {state.newVersion} is ready.</span>
        <button
          className="link"
          onClick={async () => {
            setErr(null);
            const res = await window.launcher.installUpdate();
            if (!res.ok) setErr(res.error.message);
          }}
        >
          Restart to update
        </button>
        {err && <span className="err">{err}</span>}
      </div>
    );
  }
  if (state.phase === 'unavailable' || state.phase === 'error') {
    return <div className="banner warn">{state.message}</div>;
  }
  return null;
}
