#!/usr/bin/env node
// Pip командалық жолы:  pip toast "Сәлем" | pip card "Сабақ" "Кабинет 12" --color orange --sec 20 | pip mood happy 5 | pip state | pip listen
import { makeTransport, clean, field } from "./transport.js";

const argv = process.argv.slice(2);
const opts = {};
const pos = [];
for (let i = 0; i < argv.length; i++) {
  if (argv[i].startsWith("--")) { opts[argv[i].slice(2)] = argv[i + 1]; i++; } else pos.push(argv[i]);
}
if (opts.transport) process.env.PIP_TRANSPORT = opts.transport;
if (opts.port) process.env.PIP_PORT = opts.port;
const [cmd, ...a] = pos;
const usage = `Қолдану:
  pip toast "мәтін"
  pip card "тақырып" "мәтін" [--color orange|#RRGGBB] [--sec 10]
  pip mood happy|sad|love|... [секунд]
  pip state | pip api | pip listen
  pip raw "команда"        (қолмен команда, мысалы: raw "snd 8")
Орта: PIP_PORT=/dev/ttyACM0, PIP_TRANSPORT=serial|ble|mock`;
if (!cmd) { console.log(usage); process.exit(1); }

const t = await makeTransport();
t.on("event", (e) => console.log(e));
let line;
if (cmd === "toast") line = "toast " + clean(a.join(" "), 40);
else if (cmd === "card") line = ["card " + field(a[0], 60), field(a[1] ?? "", 190), field(opts.color ?? "", 8), field(opts.sec ?? "10", 3)].join("|");
else if (cmd === "mood") line = `mood ${clean(a[0], 12)} ${clean(a[1] ?? "4", 2)}`;
else if (cmd === "state" || cmd === "api") line = cmd;
else if (cmd === "raw") line = clean(a.join(" "), 200);
else if (cmd === "listen") { console.log("Оқиғаларды тыңдап тұрмын (Ctrl+C):"); await new Promise(() => {}); }
else { console.log(usage); await t.close(); process.exit(1); }
const r = await t.send(line);
console.log(r);
await new Promise((res) => setTimeout(res, cmd === "card" ? 150 : 0));
await t.close();
process.exit(r.startsWith("OK") || r.startsWith("EYEPET") ? 0 : 2);
