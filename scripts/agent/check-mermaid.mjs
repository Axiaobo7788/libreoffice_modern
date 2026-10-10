#!/usr/bin/env node
// Validate actual Mermaid syntax without controlling a browser or installing globally.
import fs from 'node:fs/promises';
import path from 'node:path';
import { createRequire } from 'node:module';
import { pathToFileURL } from 'node:url';

const [moduleDirectory, ...files] = process.argv.slice(2);
if (!moduleDirectory || !files.length) {
  console.error('Usage: node scripts/agent/check-mermaid.mjs <node_modules> <markdown-file> [...]');
  process.exit(2);
}
try {
  const resolve = createRequire(path.resolve(moduleDirectory, '__recovery__.cjs'));
  const { JSDOM } = resolve('jsdom');
  const dom = new JSDOM('<!doctype html><html><body></body></html>');
  globalThis.window = dom.window;
  globalThis.document = dom.window.document;
  const { default: mermaid } = await import(pathToFileURL(resolve.resolve('mermaid')).href);
  mermaid.initialize({ startOnLoad: false, securityLevel: 'strict' });
  const results = [];
  for (const file of files) {
    const text = await fs.readFile(file, 'utf8');
    const diagrams = [...text.matchAll(/```mermaid\n([\s\S]*?)\n```/g)];
    if (!diagrams.length) throw new Error(`No Mermaid block in ${file}`);
    for (const diagram of diagrams) {
      const parsed = await mermaid.parse(diagram[1]);
      results.push({ file, diagramType: parsed.diagramType, syntax: 'PASS' });
    }
  }
  console.log(JSON.stringify({ status: 'VERIFIED', results,
    rendering: 'NOT RUN; syntax parsing only, no browser UI interaction' }, null, 2));
} catch (error) {
  console.error(JSON.stringify({ status: 'BLOCKED', error: error.message }, null, 2));
  process.exit(1);
}
