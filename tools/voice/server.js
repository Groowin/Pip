// Ноутбукте/серверде іске қосу: GEMINI_API_KEY=... PIP_KEY=... node server.js  (Node 18+)
import http from "node:http";
import { handle } from "./core.js";
const port = parseInt(process.env.PORT || "8787", 10);
http.createServer(async (rq, rs) => {
  const chunks = [];
  for await (const c of rq) { chunks.push(c); if (chunks.reduce((a, b) => a + b.length, 0) > 500000) { rs.writeHead(413).end("тым ұзын"); return; } }
  const body = Buffer.concat(chunks);
  const req = new Request(`http://${rq.headers.host || "localhost"}${rq.url}`, { method: rq.method, headers: rq.headers, body: rq.method === "POST" ? body : undefined });
  const r = await handle(req, process.env);
  const out = Buffer.from(await r.arrayBuffer());
  const h = {}; r.headers.forEach((v, k) => (h[k] = v)); h["content-length"] = out.length;
  rs.writeHead(r.status, h).end(out);
}).listen(port, () => console.log(`Pip voice server: http://localhost:${port}/v1/voice`));
