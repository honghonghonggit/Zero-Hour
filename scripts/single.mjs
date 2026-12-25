// 화면 전체를 html 파일 하나로 묶는다. 설치 없이 더블클릭으로 열린다. cd web && npm run single
import fs from 'node:fs';
import { createRequire } from 'node:module';
import { pathToFileURL } from 'node:url';
const { build } = await import(pathToFileURL(createRequire(process.cwd() + '/package.json').resolve('vite')).href);
const r = await build({ logLevel: 'warn', build: { write: false, assetsInlineLimit: 1e9, cssCodeSplit: false } });
const out = r.output, css = out.filter((o) => o.fileName.endsWith('.css')).map((o) => o.source).join('');
const js = out.filter((o) => o.type === 'chunk').map((o) => o.code).join('\n').replaceAll('</script', '<\\/script');
const files = Object.fromEntries(['zero_hour.wasm', ...fs.readdirSync('public/samples').map((f) => 'samples/' + f)].map((f) => [f, 'data:application/octet-stream;base64,' + fs.readFileSync('public/' + f, 'base64')]));
const html = out.find((o) => o.fileName === 'index.html').source
  .replace(/<link rel="stylesheet"[^>]*>/, () => `<style>${css}</style>`)
  .replace(/<script type="module"[^>]*><\/script>/, '')
  .replace('</body>', () => `<script>const ZH_FILES=${JSON.stringify(files)}</script><script type="module">${js}</script></body>`);
fs.mkdirSync('dist-single', { recursive: true });
fs.writeFileSync('dist-single/Zero-Hour.html', html);
console.log('web/dist-single/Zero-Hour.html', (html.length / 1e6).toFixed(1) + 'MB');
