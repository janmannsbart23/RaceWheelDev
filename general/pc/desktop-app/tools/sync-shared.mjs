/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Kopiert den gemeinsamen Code des Web-Flashers nach src/shared/ (SLCAN, ISO-TP, UDS, Flash-Ablauf,
// USB-Installation mit esptool-js). Es gibt nur eine Quelle: general/pc/webflasher. src/shared/ ist
// in .gitignore und wird bei jedem "npm start" / "npm run dist" neu erzeugt.
import { cpSync, mkdirSync, existsSync, rmSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const app = join(here, '..');
const wf = join(app, '..', 'webflasher');
const out = join(app, 'src', 'shared');

if (!existsSync(join(wf, 'js', 'core.js'))) {
	console.error(`Web-Flasher nicht gefunden: ${wf}`);
	process.exit(1);
}
rmSync(out, { recursive: true, force: true });
mkdirSync(join(out, 'js'), { recursive: true });
cpSync(join(wf, 'js', 'core.js'), join(out, 'js', 'core.js'));
cpSync(join(wf, 'js', 'install.js'), join(out, 'js', 'install.js'));
cpSync(join(wf, 'vendor'), join(out, 'vendor'), { recursive: true });
console.log('src/shared aktualisiert (core.js, install.js, esptool-js)');
