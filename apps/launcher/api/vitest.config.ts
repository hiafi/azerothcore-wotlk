import { defineConfig } from 'vitest/config';

export default defineConfig({
  test: {
    include: ['test/**/*.test.ts'],
    globalSetup: ['test/global-setup.ts'],
    testTimeout: 30_000,
    hookTimeout: 120_000,
    // One MySQL container shared by every file; each file uses its own schema names, so files may run in parallel,
    // but keep it single-threaded: the host is shared with C++ builds.
    fileParallelism: false,
  },
});
