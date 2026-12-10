// Dev shim: `npm run auth-probe -- --host ... --user ...`. The real CLI is src/auth-probe.ts (shipped as
// dist/auth-probe.js so it also runs inside the docker network).
import '../src/auth-probe.js';
