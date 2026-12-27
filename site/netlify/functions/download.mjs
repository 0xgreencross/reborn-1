// SPDX-License-Identifier: GPL-3.0-only
// The firmware, its source and its manual, for someone with an install link.
import { answer, body, mayInstall, store } from "../lib/beta.mjs";
import { files, info } from "../lib/private.mjs";

export default async (req, context) => {
  const b = await body(req);
  if (!(await mayInstall(store(context), b?.key))) return answer(403, { error: "key" });
  if (!Object.hasOwn(files, b.file)) return answer(404, { error: "file" });
  const f = files[b.file];
  return new Response(Buffer.from(f.b64, "base64"), {
    headers: {
      "content-type": f.type, "cache-control": "no-store", "content-disposition": `attachment; filename="${f.name}"`,
      "x-version": info.version, "x-product": info.product, "x-sha256": info.sha256,
    },
  });
};

export const config = {
  path: "/api/download",
  method: "POST",
  rateLimit: { action: "rate_limit", aggregateBy: ["ip", "domain"], windowSize: 60, windowLimit: 30 },
};
