// Cloudflare Worker: wrangler deploy. Құпиялар: wrangler secret put GEMINI_API_KEY / PIP_KEY
import { handle } from "./core.js";
export default { fetch: (req, env) => handle(req, env) };
