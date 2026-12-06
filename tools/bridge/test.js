// Құрылғысыз сынау: MCP клиент -> mcp.js (mock Pip). Іске қосу: npm test
import { Client } from "@modelcontextprotocol/sdk/client/index.js";
import { StdioClientTransport } from "@modelcontextprotocol/sdk/client/stdio.js";
import { clean, field } from "./transport.js";
import assert from "node:assert";

// 1) тазалау: жаңа жол арқылы команда енгізу мүмкін емес
assert.strictEqual(clean("a\nfactory\r\nb", 40), "a factory b");
assert.strictEqual(clean("x".repeat(100), 10).length, 10);
assert.strictEqual(clean("Сәлем\u0000", 40), "Сәлем");
assert.strictEqual(field("a|b", 10), "a/b");

const tr = new StdioClientTransport({ command: "node", args: ["mcp.js"], env: { ...process.env, PIP_TRANSPORT: "mock" } });
const c = new Client({ name: "t", version: "0" });
await c.connect(tr);
const names = (await c.listTools()).tools.map((t) => t.name).sort();
assert.deepStrictEqual(names, ["pip_card", "pip_events", "pip_mood", "pip_notify", "pip_state"]);
const r1 = await c.callTool({ name: "pip_notify", arguments: { text: "Билд дайын\nfactory" } });
assert.match(r1.content[0].text, /^OK toast/);
const r2 = await c.callTool({ name: "pip_card", arguments: { title: "Сабақ", body: "Кабинет 12", color: "orange", seconds: 20 } });
assert.match(r2.content[0].text, /^OK card/);
const r3 = await c.callTool({ name: "pip_mood", arguments: { mood: "happy" } });
assert.match(r3.content[0].text, /^OK mood/);
const r4 = await c.callTool({ name: "pip_state", arguments: {} });
assert.match(r4.content[0].text, /OK api 1[\s\S]*OK state/);
await new Promise((r) => setTimeout(r, 100));
const r5 = await c.callTool({ name: "pip_events", arguments: {} });
assert.match(r5.content[0].text, /card done/);
const bad = await c.callTool({ name: "pip_mood", arguments: { mood: "factory" } }).catch((e) => ({ isError: true, e }));
assert.ok(bad.isError);
await c.close();
console.log("OK: бәрі өтті");
