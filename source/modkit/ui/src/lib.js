// Small helpers: elements, requests, messages, dialogs.
export function h(tag, props, ...kids) {
  const [t, ...cls] = tag.split("."); const e = document.createElement(t); if (cls.length) e.className = cls.join(" ");
  for (const [k, v] of Object.entries(props || {})) {
    if (v == null || v === false) continue;
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = (e.className + " " + v).trim();
    else if (["value", "checked", "disabled", "hidden", "selected", "htmlFor", "indeterminate"].includes(k)) e[k] = v;
    else e.setAttribute(k, v === true ? "" : v);
  }
  add(e, kids); return e;
}
function add(e, kids) { for (const k of kids.flat(9)) if (k != null && k !== false && k !== "") e.append(k instanceof Node ? k : String(k)); }
export function fill(e, ...kids) { e.replaceChildren(); add(e, kids); return e; }
export async function api(method, path, body, raw) {
  let r;
  try { r = await fetch("/api/" + path, { method, headers: method === "GET" ? {} : { "X-Kit": "1" }, body: raw || (body === undefined ? undefined : JSON.stringify(body)) }); }
  catch { throw new Error("The Mod Kit has been closed. Start LOTLModKit.exe again."); }
  const d = await r.json().catch(() => ({ error: "The Mod Kit did not answer properly." }));
  if (!r.ok) { const e = new Error(d.error || "Something went wrong."); e.status = r.status; throw e; }
  return d;
}
let toastEl, toastT;
export function toast(text, bad) {
  toastEl?.remove(); clearTimeout(toastT);
  toastEl = h("div.toast", { class: bad ? "bad" : "", role: bad ? "alert" : "status" }, cap(text)); document.body.append(toastEl);
  toastT = setTimeout(() => toastEl.remove(), bad ? 9000 : 3500);
}
export const cap = (s) => s ? s[0].toUpperCase() + s.slice(1) + (/[.!?:]$/.test(s) || s.length < 34 ? "" : ".") : s;
export async function act(fn, done) { try { const r = await fn(); if (done) toast(done); return r === undefined ? true : r; } catch (e) { toast(e.message, true); return false; } }
export function dialog(title, content, buttons) {
  return new Promise((res) => {
    const d = h("dialog", { "aria-label": title }); const close = (v) => { d.close(); d.remove(); res(v); };
    d.addEventListener("cancel", (e) => { e.preventDefault(); close(null); });
    d.addEventListener("mousedown", (e) => { if (e.target === d) close(null); });
    fill(d, h("form", { onsubmit: (e) => { e.preventDefault(); const b = d.querySelector("button.main"); b && b.click(); } }, h("h2", null, title), content,
      h("div.row.end", null, buttons.map(([label, value, cls]) => h("button.b", { type: "button", class: cls || "", onclick: async () => { const v = typeof value === "function" ? await value() : value; if (v !== undefined) close(v); } }, label)))));
    document.body.append(d); d.showModal(); (d.querySelector("[autofocus]") || d.querySelector("input,select,button"))?.focus();
  });
}
export const num = (v) => typeof v === "number" ? (Number.isInteger(v) ? String(v) : String(+v.toPrecision(6))) : v === true ? "yes" : v === false ? "no" : v == null ? "" : String(v);
export const plain = (s) => String(s).toLowerCase().normalize("NFKD").replace(/[^a-z0-9 ]/g, "");
export const hit = (q, ...where) => { const w = plain(q).split(" ").filter(Boolean); const t = plain(where.join(" ")); return w.every((x) => t.includes(x)); };
