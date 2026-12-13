// Run the browser and accessibility suites, preserving a failing exit status.
import {spawnSync} from 'node:child_process';
import {fileURLToPath} from 'node:url';

let failed = false;

for (const name of ['browser.mjs', 'catalogue_browser.mjs', 'accessibility.mjs']) {
  console.log(`\nBrowser test: ${name}`);
  const file = new URL(`../../test/frontend/${name}`, import.meta.url);
  const result = spawnSync(process.execPath, [fileURLToPath(file)], {stdio: 'inherit', env: process.env});
  if (result.status !== 0) 
    failed = true;
}

if (failed) process.exitCode = 1;
