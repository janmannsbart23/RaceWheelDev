/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Stellt sicher, dass Electron vollständig installiert ist (läuft vor jedem "npm start").
 *
 * Zwei Stolpersteine mit neuem npm/Node:
 *   - npm 11 führt das postinstall-Skript von electron ohne Freigabe (allowScripts) nicht aus.
 *   - extract-zip bricht unter Node 26 nach der ersten Datei still ab (dist/ enthält dann nur
 *     LICENSES.chromium.html).
 * Deshalb: Zip mit @electron/get laden (Cache unter %LOCALAPPDATA%\electron\Cache) und mit dem
 * tar von Windows (bsdtar, kann zip) bzw. unzip entpacken, dann path.txt schreiben.
 */
import { createRequire } from 'node:module';
import { existsSync, readFileSync, writeFileSync, rmSync, mkdirSync, renameSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { execFileSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';

const app = join(dirname(fileURLToPath(import.meta.url)), '..');
const require = createRequire(join(app, 'package.json'));
const eDir = dirname(require.resolve('electron/package.json'));
const { version } = require('electron/package.json');
const exe = { win32: 'electron.exe', darwin: 'Electron.app/Contents/MacOS/Electron' }[process.platform] || 'electron';
const dist = join(eDir, 'dist');

const installed = () => {
	try {
		return readFileSync(join(dist, 'version'), 'utf8').replace(/^v/, '').trim() === version
			&& readFileSync(join(eDir, 'path.txt'), 'utf8') === exe
			&& existsSync(join(dist, exe));
	} catch (e) { return false; }
};

if (installed()) process.exit(0);

console.log(`Electron ${version} wird eingerichtet (einmalig) …`);
const { downloadArtifact } = require('@electron/get');
const zip = await downloadArtifact({
	version, artifactName: 'electron', platform: process.platform, arch: process.arch,
	checksums: require('electron/checksums.json'),
});
rmSync(dist, { recursive: true, force: true });
mkdirSync(dist, { recursive: true });
// Entpacker der Reihe nach: Windows-tar (bsdtar), PowerShell, unzip
const tries = [
	['tar', ['-xf', zip, '-C', dist]],
	['powershell', ['-NoProfile', '-Command', `Expand-Archive -LiteralPath '${zip}' -DestinationPath '${dist}' -Force`]],
	['unzip', ['-q', '-o', zip, '-d', dist]],
];
for (const [cmd, args] of tries) {
	try {
		execFileSync(cmd, args, { stdio: 'pipe' });
		if (existsSync(join(dist, exe))) break;
	} catch (e) { /* nächster Entpacker */ }
}
if (existsSync(join(dist, 'electron.d.ts'))) renameSync(join(dist, 'electron.d.ts'), join(eDir, 'electron.d.ts'));
writeFileSync(join(eDir, 'path.txt'), exe);
if (!installed()) {
	console.error(`Electron ist nach dem Entpacken unvollständig (${join(dist, exe)} fehlt). Virenscanner?`);
	process.exit(1);
}
console.log('Electron bereit.');
