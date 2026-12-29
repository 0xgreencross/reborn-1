// SPDX-License-Identifier: GPL-3.0-only
// Is there a place left in the beta? Yes or no, and how many once half of them are taken.
// Netlify keeps the answer for a minute, so a busy day asks the store no more often than that.
import { LIMIT, TELL, answer, placesLeft, store } from "../lib/beta.mjs";

export default async (req, context) => {
  const left = await placesLeft(store(context)), r = answer(200, { open: left > 0, ...(left > 0 && left <= LIMIT - TELL && { left }) });
  r.headers.set("cache-control", "public, max-age=60");
  r.headers.set("netlify-cdn-cache-control", "public, s-maxage=60");
  return r;
};

export const config = { path: "/api/places", method: "GET" };
