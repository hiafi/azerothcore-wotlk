import { useEffect, useState } from 'react';
import type { AfterLaunch, AuthState, ErrorView, PatchProgress, Settings as SettingsT } from '../../../shared/types';
import { MAX_PASSWORD, loginPasswordError, newPasswordError } from '../../../shared/validation';
import { Field } from '../components/Field';
import { ProgressPanel } from '../components/ProgressPanel';

interface Props {
  auth: AuthState;
  settings: SettingsT;
  onSettingsChanged: (s: SettingsT) => void;
  onLogout: () => void;
  onBack: () => void;
  onSessionError: (e: ErrorView) => void;
}

export function Settings({ auth, settings, onSettingsChanged, onLogout, onBack, onSessionError }: Props) {
  const [message, setMessage] = useState<string | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [current, setCurrent] = useState('');
  const [next, setNext] = useState('');
  const [repeat, setRepeat] = useState('');
  const [busy, setBusy] = useState(false);
  const [verifying, setVerifying] = useState(false);
  const [progress, setProgress] = useState<PatchProgress | null>(null);

  useEffect(() => window.launcher.onPatchProgress(setProgress), []);

  const pick = async () => {
    setError(null);
    const res = await window.launcher.pickWowFolder();
    if (res.ok) onSettingsChanged(res.data);
    else setError(res.error.message);
  };

  const setAfter = async (v: AfterLaunch) => {
    const res = await window.launcher.setAfterLaunch(v);
    if (res.ok) onSettingsChanged(res.data);
  };

  const verify = async () => {
    setError(null);
    setMessage(null);
    setVerifying(true);
    const res = await window.launcher.runPatch('verify');
    setVerifying(false);
    if (!res.ok) {
      setError(res.error.message);
      onSessionError(res.error);
    } else if (res.data.failed > 0) setError(`${res.data.failed} file(s) failed to download.`);
    else setMessage(`Checked ${res.data.checked} files, repaired ${res.data.updated}.`);
  };

  const changePassword = async (e: React.FormEvent) => {
    e.preventDefault();
    setError(null);
    setMessage(null);
    const err =
      loginPasswordError(current) ??
      newPasswordError(next) ??
      (next !== repeat ? 'The new passwords do not match.' : null);
    if (err) return setError(err);
    setBusy(true);
    const res = await window.launcher.changePassword(current, next);
    setBusy(false);
    if (res.ok) {
      setMessage('Password changed.');
      setCurrent('');
      setNext('');
      setRepeat('');
    } else {
      setError(res.error.message);
      onSessionError(res.error);
    }
  };

  return (
    <div className="settings">
      <div className="settings-head">
        <h1>Settings</h1>
        <button className="link" onClick={onBack} disabled={verifying}>
          Back
        </button>
      </div>
      <div className="settings-cols">
        <section className="panel">
          <h2>Game</h2>
          <p className="path" title={settings.wowFolder ?? ''}>
            {settings.wowFolder ?? 'No folder selected'}
          </p>
          <p className="muted">
            {settings.wowFolderValid
              ? settings.wowFolderSource === 'portable'
                ? 'Using the folder this launcher is in.'
                : 'Wow.exe found.'
              : 'Wow.exe not found here.'}
          </p>
          <div className="row">
            <button className="secondary" onClick={pick} disabled={verifying}>
              Change folder
            </button>
            <button className="secondary" onClick={verify} disabled={verifying || !settings.wowFolderValid}>
              {verifying ? 'Verifying...' : 'Verify files'}
            </button>
            <button className="secondary" onClick={() => void window.launcher.openLogsFolder()}>
              Open logs
            </button>
          </div>
          <label className="field">
            <span>After starting the game</span>
            <select value={settings.afterLaunch} onChange={(e) => void setAfter(e.target.value as AfterLaunch)}>
              <option value="minimize">Minimize the launcher</option>
              <option value="close">Close the launcher</option>
              <option value="stay">Keep it open</option>
            </select>
          </label>
        </section>
        <form className="panel" onSubmit={changePassword}>
          <h2>Account: {auth.account?.username}</h2>
          <Field
            label="Current password"
            type="password"
            value={current}
            onChange={(e) => setCurrent(e.target.value)}
            maxLength={MAX_PASSWORD}
          />
          <Field
            label="New password"
            type="password"
            value={next}
            onChange={(e) => setNext(e.target.value)}
            maxLength={MAX_PASSWORD}
          />
          <Field
            label="Repeat new password"
            type="password"
            value={repeat}
            onChange={(e) => setRepeat(e.target.value)}
            maxLength={MAX_PASSWORD}
          />
          <div className="row">
            <button className="secondary" type="submit" disabled={busy}>
              {busy ? 'Changing...' : 'Change password'}
            </button>
            <button className="secondary" type="button" onClick={onLogout} disabled={verifying}>
              Log out
            </button>
          </div>
        </form>
      </div>
      {verifying && <ProgressPanel progress={progress} idleText="Verifying..." />}
      {error && (
        <p className="err" role="alert">
          {error}
        </p>
      )}
      {message && <p className="ok-text">{message}</p>}
    </div>
  );
}
