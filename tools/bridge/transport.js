// Pip-ке қосылу тасымалдағыштары. Бәрінде бірдей интерфейс:
//   await t.open();  const reply = await t.send("toast Сәлем");  t.on("event", line => ...);  await t.close();
import { EventEmitter } from "node:events";

// Протоколға кірмеуі тиіс таңбаларды тазалайды. МАҢЫЗДЫ: жаңа жол таңбасы болса, мәтін ішінен
// екінші команда жасауға болар еді (wifiset, factory...). Сондықтан басқару таңбалары міндетті түрде алынады.
export function clean(s, max) {
  let t = String(s ?? "").replace(/[\u0000-\u001f\u007f]+/g, " ").replace(/\s+/g, " ").trim();
  const chars = [...t];
  if (chars.length > max) t = chars.slice(0, max).join("");
  return t;
}

// Карточка өрістері: «|» бөлгіш болғандықтан мәтін ішінде «/» болып ауысады
export const field = (s, max) => clean(s, max).replaceAll("|", "/");

class LineQueue extends EventEmitter {
  constructor() { super(); this.waiters = []; this.busy = Promise.resolve(); }
  // Pip-тің бір жауабын күтеді: "OK ...", "ERR ...", "EYEPET ..." қатарлары. "EVT ..." оқиға болып кетеді.
  feed(line) {
    line = line.trim();
    if (!line) return;
    if (line.startsWith("EVT ")) { this.emit("event", line); return; }
    if (/^(OK|ERR|EYEPET)\b/.test(line)) { const w = this.waiters.shift(); if (w) w(line); }
  }
  request(write, timeoutMs = 3000) {
    // командалар кезекпен жүреді (жауапты шатастырмау үшін)
    const run = () => new Promise((resolve) => {
      const to = setTimeout(() => { const i = this.waiters.indexOf(cb); if (i >= 0) this.waiters.splice(i, 1); resolve("ERR timeout"); }, timeoutMs);
      const cb = (l) => { clearTimeout(to); resolve(l); };
      this.waiters.push(cb);
      write();
    });
    const p = this.busy.then(run, run);
    this.busy = p.catch(() => {});
    return p;
  }
}

export class SerialTransport extends LineQueue {
  constructor(path) { super(); this.path = path; this.port = null; }
  static async detect() {
    const { SerialPort } = await import("serialport");
    const list = await SerialPort.list();
    // Espressif USB (VID 303A) бірінші, содан кейін әдеттегі USB-сериялық порттар
    const esp = list.find((p) => (p.vendorId || "").toLowerCase() === "303a");
    const any = list.find((p) => /ttyACM|ttyUSB|usbmodem|usbserial|COM\d+/i.test(p.path));
    return (esp || any || {}).path;
  }
  async open() {
    const { SerialPort } = await import("serialport");
    const { ReadlineParser } = await import("@serialport/parser-readline");
    const path = this.path || (await SerialTransport.detect());
    if (!path) throw new Error("Pip порты табылмады: USB-ні қосыңыз немесе PIP_PORT=/dev/ttyACM0 көрсетіңіз");
    this.port = new SerialPort({ path, baudRate: 115200, autoOpen: false });
    await new Promise((res, rej) => this.port.open((e) => (e ? rej(e) : res())));
    const parser = this.port.pipe(new ReadlineParser({ delimiter: "\n" }));
    parser.on("data", (l) => this.feed(String(l)));
    this.path = path;
  }
  send(line) { return this.request(() => this.port.write(line + "\n")); }
  async close() { if (this.port?.isOpen) await new Promise((r) => this.port.close(r)); }
}

// BLE (Nordic UART). Тексерілмеген: noble әр ОС-та әртүрлі жұмыс істейді. Pip BLE-ге қосылып тұрса (мысалы телефон), екінші қосылым болмайды.
export class BleTransport extends LineQueue {
  constructor() { super(); this.rx = null; this.buf = ""; this.noble = null; this.periph = null; }
  async open() {
    let noble;
    try { noble = (await import("@abandonware/noble")).default; } catch { throw new Error("BLE үшін: npm i @abandonware/noble"); }
    this.noble = noble;
    await new Promise((res) => (noble.state === "poweredOn" ? res() : noble.once("stateChange", (s) => s === "poweredOn" && res())));
    const NUS = "6e400001b5a3f393e0a9e50e24dcca9e";
    const p = await new Promise((res, rej) => {
      const to = setTimeout(() => { noble.stopScanning(); rej(new Error("Pip BLE-де табылмады")); }, 12000);
      noble.on("discover", (d) => {
        const n = d.advertisement.localName || "";
        if (/pip|eyepet/i.test(n) || (d.advertisement.serviceUuids || []).includes(NUS)) { clearTimeout(to); noble.stopScanning(); res(d); }
      });
      noble.startScanning([], false);
    });
    await p.connectAsync();
    const { characteristics } = await p.discoverSomeServicesAndCharacteristicsAsync([NUS], []);
    const rx = characteristics.find((c) => c.uuid === "6e400002b5a3f393e0a9e50e24dcca9e");
    const tx = characteristics.find((c) => c.uuid === "6e400003b5a3f393e0a9e50e24dcca9e");
    if (!rx || !tx) throw new Error("Pip UART сипаттамалары табылмады");
    this.rx = rx; this.periph = p;
    tx.on("data", (d) => {
      this.buf += d.toString("utf8");
      let i;
      while ((i = this.buf.indexOf("\n")) >= 0) { this.feed(this.buf.slice(0, i)); this.buf = this.buf.slice(i + 1); }
    });
    await tx.subscribeAsync();
  }
  send(line) {
    return this.request(async () => {
      const data = Buffer.from(line + "\n", "utf8");
      for (let o = 0; o < data.length; o += 20) await this.rx.writeAsync(data.subarray(o, o + 20), true);
    });
  }
  async close() { try { await this.periph?.disconnectAsync(); } catch {} }
}

// Құрылғысыз сынау үшін: Pip-тің жауаптарын еліктейді
export class MockTransport extends LineQueue {
  constructor() { super(); this.log = []; }
  async open() {}
  send(line) {
    return this.request(() => {
      this.log.push(line);
      setTimeout(() => {
        if (line === "api") this.feed("OK api 1 fw=mock caps=card,toast,mood,snd,timer,notif,remind,state");
        else if (line === "state") this.feed("OK state clk=0 vol=55 aod=2 soff=60 acc=0 th=0 ble=1 wifi=1 wxfx=1 min=0 pomo=0 rem=1");
        else if (line.startsWith("card ")) { this.feed("OK card"); setTimeout(() => this.feed("EVT card done"), 20); }
        else if (/^(toast|mood) /.test(line)) this.feed("OK " + line.split(" ")[0]);
        else this.feed("ERR unknown");
      }, 5);
    });
  }
  async close() {}
}

export async function makeTransport(kind = process.env.PIP_TRANSPORT || "serial") {
  const t = kind === "mock" ? new MockTransport() : kind === "ble" ? new BleTransport() : new SerialTransport(process.env.PIP_PORT);
  await t.open();
  return t;
}
