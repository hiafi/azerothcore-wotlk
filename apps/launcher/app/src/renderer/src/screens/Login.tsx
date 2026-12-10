import { useState } from 'react';
import type { AuthState } from '../../../shared/types';
import { loginPasswordError } from '../../../shared/validation';
import { Field } from '../components/Field';

interface Props {
  notice: string | null;
  onAuth: (s: AuthState) => void;
  onRegister: () => void;
}

export function Login({ notice, onAuth, onRegister }: Props) {
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);

  const submit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (busy) return;
    const err = !username.trim() ? 'Enter your username.' : loginPasswordError(password);
    if (err) return setError(err);
    setBusy(true);
    setError(null);
    const res = await window.launcher.login(username, password);
    setBusy(false);
    if (res.ok) onAuth(res.data);
    else setError(res.error.message);
  };

  return (
    <form className="card" onSubmit={submit}>
      <h1>Log in</h1>
      {notice && <p className="notice">{notice}</p>}
      <Field label="Username" value={username} onChange={(e) => setUsername(e.target.value)} autoFocus maxLength={64} />
      <Field
        label="Password"
        type="password"
        value={password}
        onChange={(e) => setPassword(e.target.value)}
        maxLength={128}
      />
      {error && (
        <p className="err" role="alert">
          {error}
        </p>
      )}
      <button className="primary" type="submit" disabled={busy}>
        {busy ? 'Logging in...' : 'Log in'}
      </button>
      <p className="muted switch">
        Need an account?{' '}
        <button type="button" className="link" onClick={onRegister}>
          Register with an invite code
        </button>
      </p>
    </form>
  );
}
