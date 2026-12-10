import { useCallback, useEffect, useState } from 'react';
import type { AppInfo, AuthState, ErrorView, Settings as SettingsT, UpdaterState } from '../../shared/types';
import { TitleBar } from './components/TitleBar';
import { UpdateBanner } from './components/UpdateBanner';
import { Home } from './screens/Home';
import { Login } from './screens/Login';
import { Register } from './screens/Register';
import { Settings } from './screens/Settings';

type Screen = 'login' | 'register' | 'home' | 'settings';

export function App() {
  const [info, setInfo] = useState<AppInfo | null>(null);
  const [auth, setAuth] = useState<AuthState | null>(null);
  const [settings, setSettings] = useState<SettingsT | null>(null);
  const [updater, setUpdater] = useState<UpdaterState | null>(null);
  const [screen, setScreen] = useState<Screen>('login');
  const [loaded, setLoaded] = useState(false);
  const [notice, setNotice] = useState<string | null>(null);

  useEffect(() => {
    let alive = true;
    void (async () => {
      const [i, a, s, u] = await Promise.all([
        window.launcher.getInfo(),
        window.launcher.getAuthState(),
        window.launcher.getSettings(),
        window.launcher.getUpdaterState(),
      ]);
      if (!alive) return;
      setInfo(i);
      setUpdater(u);
      if (s.ok) setSettings(s.data);
      if (a.ok) {
        setAuth(a.data);
        setNotice(a.data.notice);
        setScreen(a.data.loggedIn ? 'home' : 'login');
      }
      setLoaded(true);
    })();
    const off = window.launcher.onUpdaterState((s) => setUpdater(s));
    return () => {
      alive = false;
      off();
    };
  }, []);

  const onAuth = useCallback((s: AuthState) => {
    setAuth(s);
    setNotice(null);
    setScreen('home');
    void window.launcher.getSettings().then((r) => r.ok && setSettings(r.data));
  }, []);

  /** A dead session (401/403 on a patch or account call) sends the player back to the login screen. */
  const onSessionError = useCallback((e: ErrorView) => {
    if (e.code === 'session_expired') {
      setNotice(e.message);
      setAuth(null);
      setScreen('login');
    }
  }, []);

  const logout = async () => {
    const res = await window.launcher.logout();
    if (res.ok) setAuth(res.data);
    setNotice(null);
    setScreen('login');
  };

  return (
    <div className="app">
      <TitleBar title={info?.name ?? ''} version={info?.version ?? ''} />
      <UpdateBanner state={updater} />
      <main className="stage">
        {!loaded && <p className="muted center">Loading...</p>}
        {loaded && screen === 'login' && (
          <Login notice={notice} onAuth={onAuth} onRegister={() => setScreen('register')} />
        )}
        {loaded && screen === 'register' && <Register onAuth={onAuth} onBack={() => setScreen('login')} />}
        {loaded && screen === 'home' && auth && (
          <Home
            auth={auth}
            settings={settings}
            onSettingsChanged={setSettings}
            onSessionError={onSessionError}
            onOpenSettings={() => setScreen('settings')}
          />
        )}
        {loaded && screen === 'settings' && auth && settings && (
          <Settings
            auth={auth}
            settings={settings}
            onSettingsChanged={setSettings}
            onLogout={() => void logout()}
            onBack={() => setScreen('home')}
            onSessionError={onSessionError}
          />
        )}
      </main>
    </div>
  );
}
