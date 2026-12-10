import { contextBridge, ipcRenderer } from 'electron';
import type { LauncherApi, PatchProgress, UpdaterState } from '../shared/types';
import { CHANNELS } from '../shared/types';

// One explicit wrapper per method: the renderer gets no generic ipcRenderer, and never supplies a filesystem path.
const api: LauncherApi = {
  getInfo: () => ipcRenderer.invoke(CHANNELS.getInfo),
  windowControl: (action) => ipcRenderer.invoke(CHANNELS.windowControl, action),
  login: (username, password) => ipcRenderer.invoke(CHANNELS.login, username, password),
  register: (inviteCode, username, password, email) =>
    ipcRenderer.invoke(CHANNELS.register, inviteCode, username, password, email),
  logout: () => ipcRenderer.invoke(CHANNELS.logout),
  changePassword: (currentPassword, newPassword) =>
    ipcRenderer.invoke(CHANNELS.changePassword, currentPassword, newPassword),
  getAuthState: () => ipcRenderer.invoke(CHANNELS.getAuthState),
  getStatus: () => ipcRenderer.invoke(CHANNELS.getStatus),
  getSettings: () => ipcRenderer.invoke(CHANNELS.getSettings),
  pickWowFolder: () => ipcRenderer.invoke(CHANNELS.pickWowFolder),
  setAfterLaunch: (value) => ipcRenderer.invoke(CHANNELS.setAfterLaunch, value),
  openLogsFolder: () => ipcRenderer.invoke(CHANNELS.openLogsFolder),
  runPatch: (mode) => ipcRenderer.invoke(CHANNELS.runPatch, mode),
  cancelPatch: () => ipcRenderer.invoke(CHANNELS.cancelPatch),
  getUpdaterState: () => ipcRenderer.invoke(CHANNELS.getUpdaterState),
  installUpdate: () => ipcRenderer.invoke(CHANNELS.installUpdate),
  onPatchProgress: (cb) => {
    const handler = (_e: unknown, p: PatchProgress) => cb(p);
    ipcRenderer.on(CHANNELS.patchProgress, handler);
    return () => {
      ipcRenderer.removeListener(CHANNELS.patchProgress, handler);
    };
  },
  onUpdaterState: (cb) => {
    const handler = (_e: unknown, s: UpdaterState) => cb(s);
    ipcRenderer.on(CHANNELS.updaterState, handler);
    return () => {
      ipcRenderer.removeListener(CHANNELS.updaterState, handler);
    };
  },
};

contextBridge.exposeInMainWorld('launcher', api);
