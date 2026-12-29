// SPDX-License-Identifier: GPL-3.0-only
// The front page asks this once, and the host's log counts the visits by its ?from= (src/api.js source()). Everybody can join.
import { answer } from "../lib/beta.mjs";

export default async () => {
  const r = answer(200, { open: true });
  r.headers.set("cache-control", "public, max-age=60");
  r.headers.set("netlify-cdn-cache-control", "public, s-maxage=60");
  return r;
};

export const config = { path: "/api/places", method: "GET" };
