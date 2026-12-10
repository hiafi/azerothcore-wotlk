import type { StatusView } from '../../../shared/types';

interface Props {
  status: StatusView | null;
  failed: boolean;
}

export function RealmList({ status, failed }: Props) {
  return (
    <section className="panel realms">
      <h2>Realms</h2>
      {!status && <p className="muted">{failed ? 'Status unavailable.' : 'Loading...'}</p>}
      {status && (
        <>
          <ul>
            <li>
              <span
                className={`dot ${status.authserverUp === false ? 'down' : status.authserverUp ? 'up' : 'unknown'}`}
              />
              <span className="realm-name">Login server</span>
              <span className="muted">
                {status.authserverUp === null ? '' : status.authserverUp ? 'Online' : 'Offline'}
              </span>
            </li>
            {status.realms.map((r) => (
              <li key={r.id}>
                <span className={`dot ${r.up ? 'up' : 'down'}`} />
                <span className="realm-name">{r.name}</span>
                <span className="muted">{r.up ? 'Online' : 'Offline'}</span>
              </li>
            ))}
          </ul>
          {status.online !== null && <p className="muted online">Players online: {status.online}</p>}
        </>
      )}
    </section>
  );
}
