// Сынақ: жалған Gemini сервері арқылы бүкіл жолды тексереді (нақты кілт керек емес).
import http from "node:http";
import { spawn } from "node:child_process";
import assert from "node:assert";
import { unpack, wavWrap, actionToCmd, resample16 } from "./core.js";

let seen = [];
const mock = http.createServer(async (rq, rs) => {
  const chunks = []; for await (const c of rq) chunks.push(c);
  const body = JSON.parse(Buffer.concat(chunks).toString());
  seen.push({ url: rq.url, key: rq.headers["x-goog-api-key"], body });
  rs.setHeader("content-type", "application/json");
  if (rq.url.includes("tts")) {
    const n = 24000;                                              // 1 секунд, 24 кГц, 440 Гц
    const pcm = Buffer.alloc(n * 2);
    for (let i = 0; i < n; i++) pcm.writeInt16LE(Math.round(8000 * Math.sin((2 * Math.PI * 440 * i) / 24000)), i * 2);
    const wav = Buffer.from(wavWrap(new Uint8Array(pcm), 24000));
    return rs.end(JSON.stringify({ candidates: [{ content: { parts: [{ inlineData: { mimeType: "audio/wav", data: wav.toString("base64") } }] } }] }));
  }
  const hasAudio = !!body.contents[0].parts.find((p) => p.inline_data);
  const out = hasAudio
    ? { heard: "таймер бес минут", reply: "Жарайды, бес минутқа қойдым.\nЕшкім күтпесін", actions: [{ name: "timer", value: "5" }, { name: "mood", value: "happy" }, { name: "factory_reset", value: "1" }, { name: "mood", value: "bad\nset wifi x" }] }
    : { heard: "", reply: "Сәлем!", actions: [{ name: "rates" }] };
  rs.end(JSON.stringify({ candidates: [{ content: { parts: [{ text: JSON.stringify(out) }] } }] }));
}).listen(0);
await new Promise((r) => mock.once("listening", r));
const mport = mock.address().port;

const srv = spawn("node", ["server.js"], { env: { ...process.env, PORT: "18787", PIP_KEY: "secret-key", GEMINI_API_KEY: "g-key", GEMINI_BASE: `http://localhost:${mport}` }, stdio: "pipe" });
await new Promise((r) => srv.stdout.once("data", r));
const U = "http://localhost:18787";
const post = (h, body) => fetch(U + "/v1/voice", { method: "POST", headers: h, body });
try {
  // авторизация
  assert.equal((await post({ "x-pip-key": "bad" }, "x")).status, 401);
  assert.equal((await fetch(U + "/health")).status, 200);
  assert.equal((await fetch(U + "/v1/voice")).status, 404);
  // аудио: 2 секунд тыныштық PCM
  const pcm = Buffer.alloc(16000 * 2 * 2);
  let r = await post({ "x-pip-key": "secret-key", "x-pip-mode": "audio", "x-pip-tz": "300" }, pcm);
  assert.equal(r.status, 200);
  const u = unpack(new Uint8Array(await r.arrayBuffer()));
  assert.equal(u.text, "Жарайды, бес минутқа қойдым. Ешкім күтпесін");   // жол үзілісі жойылды
  assert.deepEqual(u.cmds, ["timer 300", "mood happy 8"]);               // factory_reset және инъекция өтпейді
  assert.equal(u.pcm.length, 32000);                                      // 24 кГц -> 16 кГц: 1 с
  assert.equal(decodeURIComponent(r.headers.get("x-pip-heard")), "таймер бес минут");
  // Gemini-ге дұрыс жетті ме
  const g1 = seen.find((s) => !s.url.includes("tts"));
  assert.equal(g1.key, "g-key");
  assert.ok(g1.url.includes("gemini-3.8-flash:generateContent"));
  assert.equal(g1.body.contents[0].parts[0].inline_data.mime_type, "audio/wav");
  assert.ok(/\d{4}-\d\d-\d\d \d\d:\d\d/.test(g1.body.systemInstruction.parts[0].text));
  // мәтін режимі: дыбыс жоқ
  r = await post({ "x-pip-key": "secret-key", "x-pip-mode": "text" }, "сәлем");
  const t = unpack(new Uint8Array(await r.arrayBuffer()));
  assert.equal(t.text, "Сәлем!"); assert.deepEqual(t.cmds, ["rates"]); assert.equal(t.pcm.length, 0);
  // тым үлкен
  assert.equal((await post({ "x-pip-key": "secret-key" }, Buffer.alloc(500000))).status, 413);
  // бірліктер
  assert.equal(actionToCmd({ name: "timer", value: "0" }), null);
  assert.equal(actionToCmd({ name: "timer", value: "999" }), null);
  assert.equal(actionToCmd({ name: "timer", value: "2.4" }), "timer 120");
  assert.equal(resample16(new Uint8Array(48), 24000, 16000).length, 32);
  console.log("OK: барлық сынақ өтті");
} finally { srv.kill(); mock.close(); }
