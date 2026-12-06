#!/usr/bin/env node
// Pip MCP сервері (stdio). Claude/агентке Pip-ті құрал ретінде ашады.
import { McpServer } from "@modelcontextprotocol/sdk/server/mcp.js";
import { StdioServerTransport } from "@modelcontextprotocol/sdk/server/stdio.js";
import { z } from "zod";
import { makeTransport, clean, field } from "./transport.js";

const MOODS = ["normal", "happy", "sleepy", "surprised", "sad", "dizzy", "yawn", "angry", "curious", "love", "think", "laugh", "scared"];
let pip = null;
const events = [];
async function dev() {
  if (!pip) {
    pip = await makeTransport();
    pip.on("event", (e) => { events.push({ at: new Date().toISOString(), event: e }); if (events.length > 50) events.shift(); });
  }
  return pip;
}
const text = (s, isError = false) => ({ content: [{ type: "text", text: s }], isError });
async function run(line) {
  try { const r = await (await dev()).send(line); return text(r, !/^(OK|EYEPET)/.test(r)); }
  catch (e) { pip = null; return text("Pip-ке қосыла алмадым: " + e.message, true); }
}

const server = new McpServer({ name: "pip", version: "0.1.0" });

server.registerTool("pip_notify", {
  description: "Pip экранына қысқа хабар (toast) шығарады, дыбыс шығарады. Қысқа сөйлем (≤ 40 таңба): мысалы «Билд дайын».",
  inputSchema: { text: z.string().min(1).max(200) },
}, async ({ text: t }) => run("toast " + clean(t, 40)));

server.registerTool("pip_card", {
  description: "Pip экранына карточка шығарады: тақырып + бірнеше жол мәтін, таймері бар. Экранды басса жабылады. Мысалы: тапсырма, сабақ кестесі, еске салу.",
  inputSchema: {
    title: z.string().min(1).max(100).describe("Қысқа тақырып (≤ 25 таңба жақсы)"),
    body: z.string().max(400).optional().describe("Негізгі мәтін, ≤ 190 таңба, 5-6 жолға сияды"),
    color: z.string().max(12).optional().describe("red|green|blue|orange|yellow|pink|purple|cyan|white немесе RRGGBB; бос = Pip түсі"),
    seconds: z.number().int().min(2).max(120).optional().describe("Қанша секунд көрінеді (әдепкі 10)"),
  },
}, async ({ title, body, color, seconds }) =>
  run(["card " + field(title, 60), field(body ?? "", 190), field(color ?? "", 8), String(seconds ?? 10)].join("|")));

server.registerTool("pip_mood", {
  description: "Pip-тің көзіне эмоция береді (қуаныш, мұң, ұйқы, т.б.). Мысалы, ұзақ жұмыс сәтті біткенде happy.",
  inputSchema: { mood: z.enum(MOODS), seconds: z.number().int().min(1).max(60).optional() },
}, async ({ mood, seconds }) => run(`mood ${mood} ${seconds ?? 4}`));

server.registerTool("pip_state", {
  description: "Pip күйін және API нұсқасын қайтарады (қосылым тексеру үшін де жарайды).",
  inputSchema: {},
}, async () => {
  const a = await run("api");
  if (a.isError) return a;
  const s = await run("state");
  return text(a.content[0].text + "\n" + s.content[0].text, s.isError);
});

server.registerTool("pip_events", {
  description: "Pip жіберген соңғы оқиғалар (таймер, оятқыш, су еске салғышы, карточка жабылды т.б.).",
  inputSchema: {},
}, async () => { try { await dev(); } catch (e) { return text("Pip-ке қосыла алмадым: " + e.message, true); } return text(JSON.stringify(events, null, 1)); });

await server.connect(new StdioServerTransport());
