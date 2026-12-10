import { createHash } from 'node:crypto';
import http from 'node:http';
import type { AddressInfo } from 'node:net';

export interface FakeServerOptions {
  /** Files by URL path (no leading slash), e.g. `Data/patch-Z.mpq`. */
  files: Map<string, Buffer>;
  token?: string;
  /** Drop the connection after this many body bytes the first time a path is fetched without Range. */
  dropOnce?: Map<string, number>;
  /** Ignore Range headers entirely (always 200 full). */
  ignoreRange?: boolean;
  /** Extra handler tried first; return true when handled. */
  extra?: (req: http.IncomingMessage, res: http.ServerResponse) => boolean | Promise<boolean>;
}

export interface FakeServer {
  url: string;
  requests: { method: string; path: string; range: string | undefined; auth: string | undefined }[];
  close(): Promise<void>;
  opts: FakeServerOptions;
}

export function sha256(buf: Buffer | string): string {
  return createHash('sha256').update(buf).digest('hex');
}

export function manifestText(files: Map<string, Buffer>): string {
  return [...files.entries()].map(([p, b]) => `${p}|${sha256(b)}|${b.length}`).join('\n') + '\n';
}

export async function startFakeServer(opts: FakeServerOptions): Promise<FakeServer> {
  const requests: FakeServer['requests'] = [];
  const dropped = new Set<string>();
  const server = http.createServer(async (req, res) => {
    const path = decodeURIComponent((req.url ?? '/').split('?')[0] ?? '/').replace(/^\//, '');
    requests.push({
      method: req.method ?? 'GET',
      path,
      range: req.headers['range'],
      auth: req.headers['authorization'],
    });
    if (opts.extra && (await opts.extra(req, res))) return;
    if (opts.token && req.headers['authorization'] !== `Bearer ${opts.token}`) {
      res.writeHead(401).end('unauthorized');
      return;
    }
    const body = path === 'manifest.txt' ? Buffer.from(manifestText(opts.files)) : opts.files.get(path);
    if (!body) {
      res.writeHead(404).end('not found');
      return;
    }
    const range = req.headers['range'];
    if (range && !opts.ignoreRange) {
      const m = /^bytes=(\d+)-$/.exec(range);
      const start = m ? Number(m[1]) : NaN;
      if (!m || start >= body.length) {
        res.writeHead(416, { 'Content-Range': `bytes */${body.length}` }).end();
        return;
      }
      const slice = body.subarray(start);
      res.writeHead(206, {
        'Content-Range': `bytes ${start}-${body.length - 1}/${body.length}`,
        'Content-Length': slice.length,
      });
      res.end(slice);
      return;
    }
    const dropAt = opts.dropOnce?.get(path);
    if (dropAt !== undefined && !dropped.has(path)) {
      dropped.add(path);
      res.writeHead(200, { 'Content-Length': body.length });
      res.write(body.subarray(0, dropAt));
      setTimeout(() => res.destroy(), 20);
      return;
    }
    res.writeHead(200, { 'Content-Length': body.length });
    res.end(body);
  });
  await new Promise<void>((r) => server.listen(0, '127.0.0.1', r));
  const port = (server.address() as AddressInfo).port;
  return {
    url: `http://127.0.0.1:${port}`,
    requests,
    opts,
    close: () =>
      new Promise<void>((r) => {
        server.closeAllConnections();
        server.close(() => r());
      }),
  };
}
