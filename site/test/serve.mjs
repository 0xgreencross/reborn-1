// SPDX-License-Identifier: GPL-3.0-only
// dist/ and the functions on this computer, with a store in a scratch folder:  node test/serve.mjs [PORT]
import { createDecipheriv } from "node:crypto";
import { mkdtempSync, readFileSync } from "node:fs";
import http from "node:http";
import { tmpdir } from "node:os";
import { extname, join, normalize } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import { BlobsServer } from "@netlify/blobs/server";

const SITE = fileURLToPath(new URL("..", import.meta.url));
const KIND = { ".html": "text/html; charset=utf-8", ".css": "text/css", ".js": "text/javascript", ".png": "image/png", ".woff2": "font/woff2", ".wasm": "application/wasm" };

// a file behind the install links, as someone with a link gets it (private.py, functions/key.mjs)
export const release = () => JSON.parse(readFileSync(join(SITE, "dist/install/beta/release.json"), "utf8"));
export function opened(file, open) {
  const raw = readFileSync(join(SITE, "dist/install/beta", release().files[file].path)), end = raw.length - 16;
  const d = createDecipheriv("aes-256-gcm", Buffer.from(open, "base64"), raw.subarray(0, 12)).setAuthTag(raw.subarray(end));
  return Buffer.concat([d.update(raw.subarray(12, end)), d.final()]);
}

export async function serve(port = 0, ownerKey = "an owner key for tests only", extra = {}) {
  const blobs = new BlobsServer({ directory: mkdtempSync(join(tmpdir(), "beta-")), token: "test" });
  // it looks and then writes, so two "only if new" could both get through; Netlify's own store does it in one go. One at a time, then
  const put = blobs.put.bind(blobs); let turn = Promise.resolve();
  blobs.put = (q) => (turn = turn.then(() => put(q), () => put(q)));
  const { port: bp } = await blobs.start();
  const edgeURL = `http://localhost:${bp}`;
  process.env.NETLIFY_BLOBS_CONTEXT = Buffer.from(JSON.stringify({ edgeURL, uncachedEdgeURL: edgeURL, siteID: "test", token: "test" })).toString("base64");
  globalThis.Netlify = { env: { get: (k) => (k === "BETA_OWNER_KEY" ? ownerKey : extra[k] ?? process.env[k]) } };
  const routes = {};
  for (const f of ["signup", "places", "key", "owner", "forget", "feedback", "unsubscribe", "inbox", "dash"]) {
    const m = await import(pathToFileURL(join(SITE, "netlify/functions", f + ".mjs")));
    routes[m.config.path] = m;
  }
  // the headers Netlify adds to every file: the first block of _headers
  const headers = Object.fromEntries(readFileSync(join(SITE, "src/_headers"), "utf8").split(/^\/install/m)[0].split("\n").slice(1).filter((l) => l.trim())
    .map((l) => [l.slice(0, l.indexOf(":")).trim(), l.slice(l.indexOf(":") + 1).trim()]));
  const server = http.createServer(async (q, r) => {
    const url = new URL(q.url, `http://${q.headers.host}`), fn = routes[url.pathname];
    try {
      if (fn) {
        if (q.method !== fn.config.method) { r.writeHead(404).end(); return; }
        const parts = [];
        for await (const c of q) parts.push(c);
        const a = await fn.default(new Request(url, { method: q.method, headers: q.headers, body: q.method === "GET" ? undefined : Buffer.concat(parts) }), { deploy: { context: "dev" } });
        r.writeHead(a.status, Object.fromEntries(a.headers)).end(Buffer.from(await a.arrayBuffer()));
        return;
      }
      let p = normalize(decodeURIComponent(url.pathname));
      if (p.endsWith("/")) p += "index.html";
      const data = readFileSync(join(SITE, "dist", p));
      r.writeHead(200, { ...headers, "content-type": KIND[extname(p)] ?? "application/octet-stream" }).end(data);
    } catch (e) {
      if (e.code !== "ENOENT") console.error(e);
      r.writeHead(e.code === "ENOENT" ? 404 : 500).end();
    }
  });
  await new Promise((ok) => server.listen(port, ok));
  return { url: `http://localhost:${server.address().port}`, ownerKey, close: async () => { server.close(); server.closeAllConnections(); await blobs.stop(); } };
}

if (process.argv[1] === fileURLToPath(import.meta.url)) console.log((await serve(+(process.argv[2] ?? 8099))).url);
