import { defineConfig } from 'vitest/config';

export default defineConfig({
  define: {
    __LAUNCHER_SERVER__: JSON.stringify('https://launcher.test'),
    __LAUNCHER_NAME__: JSON.stringify('Launcher'),
    __LAUNCHER_REALMLIST__: JSON.stringify('launcher.test'),
  },
  test: {
    include: ['tests/**/*.test.ts'],
    environment: 'node',
    testTimeout: 20000,
  },
});
