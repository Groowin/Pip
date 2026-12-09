// Pip дауыс көмекшісі: ортақ ядро (Cloudflare Worker және Node бірдей қолданады).
// Кіріс: Pip жібергенін (16 кГц моно PCM немесе мәтін) Gemini-ге береді, жауап + командалар + дыбыс қайтарады.
// Gemini кілті тек осы серверде тұрады, Pip-те емес.

export const MAGIC = "PIPV";
export const DEFAULTS = {
  GEMINI_BASE: "https://generativelanguage.googleapis.com/v1beta",
  GEMINI_MODEL: "gemini-3.8-flash",            // сөйлеуді түсіну + жауап (атаулар өзгеруі мүмкін: env арқылы ауыстыр)
  GEMINI_TTS_MODEL: "gemini-3.8-flash-tts",    // дауыстау
  GEMINI_VOICE: "Kore",
};
const MAX_BODY = 400 * 1024;                   // ~12 секунд 16 кГц PCM
const MOODS = ["normal", "happy", "sleepy", "surprised", "sad", "dizzy", "yawn", "angry", "curious", "love", "think", "laugh", "scared"];

// ---------- PCM / WAV / base64 ----------
export function wavWrap(pcm, rate = 16000) {
  const h = new DataView(new ArrayBuffer(44));
  const s = (o, t) => { for (let i = 0; i < t.length; i++) h.setUint8(o + i, t.charCodeAt(i)); };
  s(0, "RIFF"); h.setUint32(4, 36 + pcm.length, true); s(8, "WAVE"); s(12, "fmt ");
  h.setUint32(16, 16, true); h.setUint16(20, 1, true); h.setUint16(22, 1, true);
  h.setUint32(24, rate, true); h.setUint32(28, rate * 2, true); h.setUint16(32, 2, true); h.setUint16(34, 16, true);
  s(36, "data"); h.setUint32(40, pcm.length, true);
  const out = new Uint8Array(44 + pcm.length);
  out.set(new Uint8Array(h.buffer), 0); out.set(pcm, 44);
  return out;
}
// WAV болса дерек бөлігін алады, әйтпесе шикі PCM деп есептейді. { pcm, rate }
export function pcmFromAudio(bytes, mime = "") {
  let rate = 24000;
  const m = /rate=(\d+)/i.exec(mime || "");
  if (m) rate = parseInt(m[1], 10);
  if (bytes.length > 44 && String.fromCharCode(...bytes.slice(0, 4)) === "RIFF") {
    const dv = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    rate = dv.getUint32(24, true) || rate;
    let p = 12;
    while (p + 8 <= bytes.length) {
      const id = String.fromCharCode(...bytes.slice(p, p + 4));
      const sz = dv.getUint32(p + 4, true);
      if (id === "data") return { pcm: bytes.slice(p + 8, Math.min(bytes.length, p + 8 + sz)), rate };
      p += 8 + sz + (sz & 1);
    }
    return { pcm: bytes.slice(44), rate };
  }
  return { pcm: bytes, rate };
}
export function resample16(pcm, fromRate, toRate = 16000) {
  const n = pcm.length >> 1;
  if (fromRate === toRate || n < 2) return pcm;
  const src = new Int16Array(pcm.buffer.slice(pcm.byteOffset, pcm.byteOffset + n * 2));
  const m = Math.floor((n * toRate) / fromRate);
  const out = new Int16Array(m);
  const k = fromRate / toRate;
  for (let i = 0; i < m; i++) {
    const p = i * k, a = Math.floor(p), f = p - a;
    const x = src[a], y = src[Math.min(a + 1, n - 1)];
    out[i] = Math.round(x + (y - x) * f);
  }
  return new Uint8Array(out.buffer);
}
export function b64enc(u8) {
  let s = "";
  for (let i = 0; i < u8.length; i += 0x8000) s += String.fromCharCode(...u8.subarray(i, i + 0x8000));
  return btoa(s);
}
export function b64dec(str) {
  const s = atob(str);
  const u = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) u[i] = s.charCodeAt(i);
  return u;
}
const enc = new TextEncoder();

// Pip-ке арналған бинарлық жауап: PIPV | ver | flags | u16 textLen | u16 cmdLen | u32 pcmLen | text | cmds | pcm
export function pack(text, cmds, pcm) {
  const t = enc.encode(text), c = enc.encode(cmds.join("\n"));
  const tl = Math.min(t.length, 400), cl = Math.min(c.length, 300);
  const out = new Uint8Array(14 + tl + cl + pcm.length);
  const dv = new DataView(out.buffer);
  out.set(enc.encode(MAGIC), 0);
  dv.setUint8(4, 1); dv.setUint8(5, pcm.length ? 1 : 0);
  dv.setUint16(6, tl, true); dv.setUint16(8, cl, true); dv.setUint32(10, pcm.length, true);
  out.set(t.subarray(0, tl), 14); out.set(c.subarray(0, cl), 14 + tl); out.set(pcm, 14 + tl + cl);
  return out;
}
export function unpack(u8) {
  const dv = new DataView(u8.buffer, u8.byteOffset, u8.byteLength);
  if (String.fromCharCode(...u8.slice(0, 4)) !== MAGIC) throw new Error("magic");
  const tl = dv.getUint16(6, true), cl = dv.getUint16(8, true), pl = dv.getUint32(10, true);
  const dec = new TextDecoder();
  return { text: dec.decode(u8.slice(14, 14 + tl)), cmds: dec.decode(u8.slice(14 + tl, 14 + tl + cl)).split("\n").filter(Boolean), pcm: u8.slice(14 + tl + cl, 14 + tl + cl + pl) };
}

// ---------- әрекеттерді Pip командасына айналдыру (қатаң ақ тізім) ----------
export function actionToCmd(a) {
  if (!a || typeof a.name !== "string") return null;
  const v = String(a.value ?? "").trim();
  switch (a.name) {
    case "timer": { const mn = Math.round(parseFloat(v)); return mn >= 1 && mn <= 180 ? `timer ${mn * 60}` : null; }
    case "cancel_timer": return "timer 0";
    case "calendar": return "cal";
    case "rates": return "rates";
    case "mood": return MOODS.includes(v) ? `mood ${v} 8` : null;
    default: return null;
  }
}

function sysPrompt(nowIso, gate) {
  return [
    "Сен Pip: пайдаланушымен сөйлесетін кішкентай, жылы дос-робот (экраны бар брелок).",
    "Жауапты өте қысқа жаз: 1-2 сөйлем, 160 таңбадан аспасын. Таза мәтін: markdown, тізім, эмодзи жоқ.",
    "Пайдаланушы қай тілде сөйлесе, сол тілде жауап бер (қазақша, орысша немесе ағылшынша).",
    `Қазіргі жергілікті уақыт: ${nowIso}.`,
    "heard өрісіне пайдаланушы не айтқанын жаз (қысқаша).",
    "Егер пайдаланушы Pip-ке әрекет тапсырса, actions тізіміне қос: timer (value = минут саны), cancel_timer, calendar (бүгінгі күнтізбені көрсету), rates (доллар/еуро/рубль бағамын көрсету), mood (value = " + MOODS.join(", ") + ").",
    "Жаңалықты, нақты бағамды немесе күнтізбе мазмұнын ойдан шығарма: оларды көрсету үшін rates/calendar әрекетін қолдан.",
    gate ? "Сөйлеу Pip-ке («Пип», «Pip», «Пиппи») арналмаса, reply бос болсын және actions бос болсын." : "Түсініксіз немесе үнсіздік болса, reply ішінде қайталап айтуды сыпайы сұра.",
  ].join("\n");
}
const SCHEMA = {
  type: "OBJECT",
  properties: {
    heard: { type: "STRING" },
    reply: { type: "STRING" },
    actions: { type: "ARRAY", items: { type: "OBJECT", properties: { name: { type: "STRING", enum: ["timer", "cancel_timer", "calendar", "rates", "mood"] }, value: { type: "STRING" } }, required: ["name"] } },
  },
  required: ["reply"],
};

async function gemini(env, model, body) {
  const base = env.GEMINI_BASE || DEFAULTS.GEMINI_BASE;
  const r = await fetch(`${base}/models/${model}:generateContent`, {
    method: "POST",
    headers: { "content-type": "application/json", "x-goog-api-key": env.GEMINI_API_KEY },
    body: JSON.stringify(body),
  });
  if (!r.ok) throw new Error(`gemini ${r.status}: ${(await r.text()).slice(0, 200)}`);
  return r.json();
}

export async function understand(env, input, nowIso, gate) {
  const parts = [];
  if (input.audio) parts.push({ inline_data: { mime_type: "audio/wav", data: b64enc(wavWrap(input.audio)) } });
  else parts.push({ text: input.text });
  const j = await gemini(env, env.GEMINI_MODEL || DEFAULTS.GEMINI_MODEL, {
    systemInstruction: { parts: [{ text: sysPrompt(nowIso, gate) }] },
    contents: [{ role: "user", parts }],
    generationConfig: { responseMimeType: "application/json", responseSchema: SCHEMA, temperature: 0.6, maxOutputTokens: 400 },
  });
  const txt = (j.candidates?.[0]?.content?.parts || []).map((p) => p.text || "").join("");
  let o;
  try { o = JSON.parse(txt); } catch { o = { reply: txt.trim().slice(0, 160), actions: [] }; }
  const reply = String(o.reply || "").replace(/[\r\n\t]+/g, " ").trim().slice(0, 300);
  const cmds = [];
  for (const a of Array.isArray(o.actions) ? o.actions.slice(0, 3) : []) { const c = actionToCmd(a); if (c && !cmds.includes(c)) cmds.push(c); }
  return { reply, cmds, heard: String(o.heard || "").slice(0, 120) };
}

export async function speak(env, text) {
  const j = await gemini(env, env.GEMINI_TTS_MODEL || DEFAULTS.GEMINI_TTS_MODEL, {
    contents: [{ parts: [{ text }] }],
    generationConfig: {
      responseModalities: ["AUDIO"],
      speechConfig: { voiceConfig: { prebuiltVoiceConfig: { voiceName: env.GEMINI_VOICE || DEFAULTS.GEMINI_VOICE } } },
    },
  });
  const part = (j.candidates?.[0]?.content?.parts || []).find((p) => (p.inlineData || p.inline_data));
  const d = part && (part.inlineData || part.inline_data);
  if (!d || !d.data) throw new Error("tts: аудио жоқ");
  const { pcm, rate } = pcmFromAudio(b64dec(d.data), d.mimeType || d.mime_type || "");
  const out = resample16(pcm, rate, 16000);
  return out.length > 16000 * 2 * 20 ? out.slice(0, 16000 * 2 * 20) : out;       // ең көбі 20 секунд
}

// ---------- сұраныс өңдеу ----------
const hits = new Map();
function limited(key, max = 30) {
  const now = Date.now();
  const a = (hits.get(key) || []).filter((t) => now - t < 60000);
  a.push(now); hits.set(key, a);
  return a.length > max;
}
function safeEq(a, b) {
  if (a.length !== b.length) return false;
  let d = 0;
  for (let i = 0; i < a.length; i++) d |= a.charCodeAt(i) ^ b.charCodeAt(i);
  return d === 0;
}
const txtResp = (code, msg) => new Response(msg, { status: code, headers: { "content-type": "text/plain; charset=utf-8" } });

export async function handle(req, env) {
  const url = new URL(req.url);
  if (url.pathname === "/health") return txtResp(200, "ok");
  if (url.pathname !== "/v1/voice" || req.method !== "POST") return txtResp(404, "жоқ");
  if (!env.PIP_KEY || !env.GEMINI_API_KEY) return txtResp(500, "сервер бапталмаған");
  if (!safeEq(req.headers.get("x-pip-key") || "", env.PIP_KEY)) return txtResp(401, "кілт қате");
  if (limited(env.PIP_KEY)) return txtResp(429, "тым жиі");
  const len = parseInt(req.headers.get("content-length") || "0", 10);
  if (len > MAX_BODY) return txtResp(413, "тым ұзын");
  const buf = new Uint8Array(await req.arrayBuffer());
  if (!buf.length || buf.length > MAX_BODY) return txtResp(buf.length ? 413 : 400, buf.length ? "тым ұзын" : "бос");
  const mode = req.headers.get("x-pip-mode") === "text" ? "text" : "audio";
  const gate = req.headers.get("x-pip-gate") === "1";
  const wantTts = mode === "audio" && req.headers.get("x-pip-tts") !== "0";
  const off = parseInt(req.headers.get("x-pip-tz") || "0", 10) || 0;                   // жергілікті белдеу, минут
  const nowIso = new Date(Date.now() + off * 60000).toISOString().slice(0, 16).replace("T", " ");
  let u;
  try {
    u = await understand(env, mode === "text" ? { text: new TextDecoder().decode(buf).slice(0, 500) } : { audio: buf }, nowIso, gate);
  } catch (e) { return txtResp(502, String(e.message || e).slice(0, 120)); }
  let pcm = new Uint8Array(0);
  if (wantTts && u.reply) { try { pcm = await speak(env, u.reply); } catch (e) { /* дыбыссыз, тек мәтін */ } }
  return new Response(pack(u.reply, u.cmds, pcm), { status: 200, headers: { "content-type": "application/octet-stream", "x-pip-heard": encodeURIComponent(u.heard) } });
}
