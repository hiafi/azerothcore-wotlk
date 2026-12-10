// electron-builder configuration: one portable Windows exe (`dist/Launcher.exe`). No installer, no electron-updater;
// the launcher updates itself (src/main/selfupdate.ts) from <server>/launcher/version.json.
/** @type {import('electron-builder').Configuration} */
module.exports = {
  appId: 'org.azerothcore.launcher',
  productName: process.env.LAUNCHER_NAME || 'Launcher',
  directories: { output: 'dist', buildResources: 'build' },
  files: ['out/**/*', 'package.json'],
  asar: true,
  compression: 'normal',
  // Unsigned: Windows SmartScreen shows "More info -> Run anyway" once.
  win: {
    target: [{ target: 'portable', arch: ['x64'] }],
    icon: 'build/icon.png',
    requestedExecutionLevel: 'asInvoker',
    publish: null,
  },
  portable: {
    artifactName: 'Launcher.exe',
    requestExecutionLevel: 'user',
    // The default is one fixed %TEMP% folder per build, and the stub deletes it on start and exit: a second
    // double-click would wipe the files of the instance that is already running. We want each launch to unpack into
    // its own $PLUGINSDIR folder (removed by NSIS on exit). The docs say `false` does that, but in electron-builder
    // 26.18 NsisTarget.js tests `typeof v === "string" || !v` before defining UNPACK_DIR_NAME, so `false` still gets
    // the per-build KSUID and only `true` leaves it undefined (the stub's `!ifdef UNPACK_DIR_NAME` then falls back to
    // $PLUGINSDIR\app). tests/misc.test.ts pins this.
    unpackDirName: true,
  },
  // Electron fuses flipped at package time: the exe cannot be turned into plain Node or started with --inspect, and
  // only loads its code from the asar.
  electronFuses: {
    runAsNode: false,
    enableNodeOptionsEnvironmentVariable: false,
    enableNodeCliInspectArguments: false,
    onlyLoadAppFromAsar: true,
  },
};
