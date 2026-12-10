// Runs a command with ELECTRON_RUN_AS_NODE removed from the environment. Some shells (including coding-agent
// sandboxes) export it, which makes the Electron binary behave as plain Node and break `electron-vite dev/preview`.
const { spawn } = require('node:child_process');
const env = { ...process.env };
delete env.ELECTRON_RUN_AS_NODE;
const [cmd, ...args] = process.argv.slice(2);
if (!cmd) {
  console.error('usage: with-clean-env.cjs <command> [args...]');
  process.exit(2);
}
const child = spawn(cmd, args, { stdio: 'inherit', env, shell: process.platform === 'win32' });
child.on('exit', (code, signal) => process.exit(code ?? (signal ? 1 : 0)));
