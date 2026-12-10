import { useState } from 'react';
import type { AuthState } from '../../../shared/types';
import {
  MAX_EMAIL,
  MAX_INVITE,
  MAX_PASSWORD,
  MAX_USERNAME,
  emailError,
  inviteError,
  newPasswordError,
  usernameError,
} from '../../../shared/validation';
import { Field } from '../components/Field';

interface Props {
  onAuth: (s: AuthState) => void;
  onBack: () => void;
}

export function Register({ onAuth, onBack }: Props) {
  const [invite, setInvite] = useState('');
  const [username, setUsername] = useState('');
  const [password, setPassword] = useState('');
  const [confirm, setConfirm] = useState('');
  const [email, setEmail] = useState('');
  const [error, setError] = useState<string | null>(null);
  const [busy, setBusy] = useState(false);

  const submit = async (e: React.FormEvent) => {
    e.preventDefault();
    if (busy) return;
    const err =
      inviteError(invite) ??
      usernameError(username) ??
      newPasswordError(password) ??
      (password !== confirm ? 'The passwords do not match.' : null) ??
      emailError(email);
    if (err) return setError(err);
    setBusy(true);
    setError(null);
    const res = await window.launcher.register(invite.trim(), username.trim(), password, email.trim() || undefined);
    setBusy(false);
    if (res.ok) onAuth(res.data);
    else setError(res.error.message);
  };

  return (
    <form className="card" onSubmit={submit}>
      <h1>Create account</h1>
      <Field
        label="Invite code"
        value={invite}
        onChange={(e) => setInvite(e.target.value)}
        autoFocus
        maxLength={MAX_INVITE}
      />
      <Field label="Username" value={username} onChange={(e) => setUsername(e.target.value)} maxLength={MAX_USERNAME} />
      <Field
        label="Password"
        type="password"
        value={password}
        onChange={(e) => setPassword(e.target.value)}
        maxLength={MAX_PASSWORD}
      />
      <Field
        label="Repeat password"
        type="password"
        value={confirm}
        onChange={(e) => setConfirm(e.target.value)}
        maxLength={MAX_PASSWORD}
      />
      <Field
        label="Email (optional)"
        type="email"
        value={email}
        onChange={(e) => setEmail(e.target.value)}
        maxLength={MAX_EMAIL}
      />
      {error && (
        <p className="err" role="alert">
          {error}
        </p>
      )}
      <button className="primary" type="submit" disabled={busy}>
        {busy ? 'Creating...' : 'Create account'}
      </button>
      <p className="muted switch">
        <button type="button" className="link" onClick={onBack}>
          Back to log in
        </button>
      </p>
    </form>
  );
}
