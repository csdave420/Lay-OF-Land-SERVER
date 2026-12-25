// The script editor.
import { EditorView, keymap, lineNumbers, highlightActiveLine, highlightActiveLineGutter, drawSelection } from "@codemirror/view";
import { EditorState } from "@codemirror/state";
import { StreamLanguage, HighlightStyle, syntaxHighlighting, bracketMatching, indentUnit, indentOnInput } from "@codemirror/language";
import { lua } from "@codemirror/legacy-modes/mode/lua";
import { defaultKeymap, history, historyKeymap, indentWithTab } from "@codemirror/commands";
import { autocompletion, closeBrackets, closeBracketsKeymap, completionKeymap } from "@codemirror/autocomplete";
import { linter, lintGutter } from "@codemirror/lint";
import { tags as t } from "@lezer/highlight";
import luaparse from "luaparse";
import { CMDS, G } from "./data.js";
const colors = syntaxHighlighting(HighlightStyle.define([
  { tag: t.keyword, color: "light-dark(#8a4a1f, #e8b184)", fontWeight: "600" }, { tag: [t.string, t.special(t.string)], color: "light-dark(#3f6d22, #a5d17f)" }, { tag: t.comment, color: "light-dark(#64736d, #8fa39c)", fontStyle: "italic" },
  { tag: [t.number, t.bool, t.atom], color: "light-dark(#9c2f24, #f0a396)" }, { tag: [t.standard(t.variableName), t.function(t.variableName)], color: "light-dark(#14648a, #7cc7ea)" }]));
export function syntaxError(text) {
  // the checker knows Lua 5.3; the two things 5.4 added are blanked out first, keeping every position
  const src = text.replace(/<(const|close)>/g, (m) => " ".repeat(m.length));
  try { luaparse.parse(src, { luaVersion: "5.3", comments: false }); return null; }
  catch (e) { if (typeof e.index !== "number") return null; return { at: Math.min(e.index, text.length), line: e.line, text: e.message.replace(/^\[\d+:\d+\]\s*/, "") }; }
}
const opts = CMDS.flatMap(([, l]) => l.map(([sig, info, ins]) => ({ label: sig.replace(/\(.*$/, ""), detail: sig.replace(/^[^(]*/, ""), info, type: "function", apply: sig.includes("(fn") || sig.includes(", fn") ? ins.trimEnd() : sig.replace(/\(.*$/, "") + (sig.includes("(") ? "(" : "") })));
function complete(c) {
  const str = c.matchBefore(/lotl\.(give|take|count|item|itemId|spawn)\(\s*["'][^"']*/);
  if (str) {
    const q = Math.max(str.text.lastIndexOf('"'), str.text.lastIndexOf("'")); const names = str.text.startsWith("lotl.spawn") ? G.data.creatures.map((x) => x.name) : G.data.items.map((x) => x.name);
    return { from: str.from + q + 1, options: names.map((label) => ({ label, type: "text" })), validFor: /^[\w '()-]*$/ };
  }
  const w = c.matchBefore(/[\w.]+/); if (!w || (w.from === w.to && !c.explicit)) return null;
  if (w.text.startsWith("l")) return { from: w.from, options: opts, validFor: /^[\w.]*$/ };
  return null;
}
export function editor(parent, text, { save, run, change, readOnly }) {
  const view = new EditorView({ parent, state: EditorState.create({ doc: text, extensions: [
    lineNumbers(), lintGutter(), history(), drawSelection(), highlightActiveLine(), highlightActiveLineGutter(), bracketMatching(), closeBrackets(), indentOnInput(), indentUnit.of("    "), EditorState.tabSize.of(4), StreamLanguage.define(lua), colors,
    autocompletion({ override: [complete] }), linter((v) => { const e = syntaxError(v.state.doc.toString()); return e ? [{ from: Math.max(0, e.at - 1), to: Math.max(e.at, Math.min(e.at + 1, v.state.doc.length)), severity: "error", message: e.text }] : []; }, { delay: 500 }),
    keymap.of([{ key: "Mod-s", preventDefault: true, run: () => (save && save(), true) }, { key: "Mod-Enter", preventDefault: true, run: () => (run && run(), true) }, ...closeBracketsKeymap, ...completionKeymap, ...defaultKeymap, ...historyKeymap, indentWithTab]),
    EditorState.readOnly.of(!!readOnly), EditorView.contentAttributes.of({ "aria-label": "Lua code" }), EditorView.updateListener.of((u) => u.docChanged && change && change())] }) });
  return { view, text: () => view.state.doc.toString(), set: (s) => view.dispatch({ changes: { from: 0, to: view.state.doc.length, insert: s } }), focus: () => view.focus(),
    insert(s) {
      const p = view.state.selection.main; const line = view.state.doc.lineAt(p.from); const pad = /^\s*/.exec(line.text)[0]; const body = s.split("\n").join("\n" + pad).replace(/[ ]+$/, (m) => (s.endsWith("\n") ? "" : m));
      const gap = body.indexOf("    \n"); view.dispatch({ changes: { from: p.from, to: p.to, insert: body }, selection: { anchor: p.from + (gap >= 0 ? gap + 4 : body.length) }, scrollIntoView: true }); view.focus();
    } };
}
