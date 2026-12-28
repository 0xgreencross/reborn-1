// SPDX-License-Identifier: GPL-3.0-only
// The firmware, its source and its manual lie encrypted beside the pages (../../private.py), so a new beta needs nothing new
// here. This gives the key of one file of one release to someone with an install link.
import { createHmac } from "node:crypto";
import { answer, body, mayInstall, store } from "../lib/beta.mjs";
import { SECRET } from "../lib/private.mjs";

const FILES = ["firmware", "source", "manual", "backup"];

export default async (req, context) => {
  const b = await body(req);
  if (!(await mayInstall(store(context), b?.key))) return answer(403, { error: "key" });
  if (!FILES.includes(b.file) || typeof b.release !== "string" || !/^[0-9a-f]{64}$/.test(b.release)) return answer(404, { error: "file" });
  return answer(200, { open: createHmac("sha256", Buffer.from(SECRET, "hex")).update(`${b.release}/${b.file}`).digest("base64") });
};

export const config = {
  path: "/api/key",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 30 },
};
