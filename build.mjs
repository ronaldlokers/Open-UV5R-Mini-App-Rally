import { readFileSync, writeFileSync } from 'node:fs';
import { resolve } from 'node:path';
const fw = resolve(process.argv[2]);
const { buildCode } = await import(fw + '/tests/userbuild.mjs');
const { verText } = await import(fw + '/web/lib/patch.js');
const manifest = JSON.parse(readFileSync('manifest.json', 'utf8'));
const source = readFileSync(manifest.source, 'utf8');
const out = resolve('rally.bin');
process.chdir(fw);
const app = await buildCode(source);
if (!(app.data[35] & 128)) throw Error('Missing Home App flag');
if (app.name !== manifest.name || verText(app.ver) !== manifest.version)
    throw Error('App name or version differs from manifest.json');
writeFileSync(out, app.data);
console.log(app.name, app.size, app.api);
