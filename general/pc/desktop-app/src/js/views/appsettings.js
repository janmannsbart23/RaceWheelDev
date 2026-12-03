/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// App: Firmware-Quelle, UDS-Schlüssel, Darstellung, automatisches Verbinden
import * as C from '../../shared/js/core.js';
import { el, toast } from '../ui.js';
import { ONLINE_BASE } from '../firmware-source.js';

export function render(ctx) {
	const { store, fw, conn } = ctx;
	const node = el('div');

	const draw = () => {
		const mode = store.get('fwMode', 'online');
		const folder = store.get('fwFolder');
		const status = el('div', { class: `note ${fw.manifest ? 'ok' : 'warn'}` },
			fw.manifest ? `Geladen: ${fw.label} · ${fw.products.length} Pakete${fw.manifest.udsKey ? ' · enthält UDS-Schlüssel' : ''}` : `Nicht geladen: ${fw.error || '–'}`);
		const reload = async () => { await fw.load(); draw(); toast(fw.manifest ? 'Firmware-Quelle geladen' : `Fehler: ${fw.error}`, fw.manifest ? 'ok' : 'err'); };

		const srcCard = el('div', { class: 'card' },
			el('h2', {}, 'Firmware-Quelle'),
			el('p', { class: 'sub' }, 'Woher Updates und USB-Pakete kommen. Format: manifest.json des Web-Flashers.'),
			el('div', { class: 'stack' },
				el('label', { class: 'row' }, el('input', { type: 'radio', name: 'src', checked: mode === 'online', onchange: () => { store.set('fwMode', 'online'); reload(); } }),
					el('div', {}, el('b', {}, 'Online-Release'), el('div', { class: 'muted small mono' }, store.get('fwUrl') || ONLINE_BASE))),
				el('label', { class: 'row' }, el('input', { type: 'radio', name: 'src', checked: mode === 'local', disabled: !window.rwHost, onchange: () => { store.set('fwMode', 'local'); reload(); } }),
					el('div', { class: 'grow' }, el('b', {}, 'Lokaler Ordner'), el('div', { class: 'muted small mono' }, folder || 'noch keiner gewählt – z. B. C:\\GIT\\SelfbuildRaceWheel_Flasher')),
					el('button', {
						class: 'small', disabled: !window.rwHost,
						onclick: async () => {
							const r = await window.rwHost.pickFirmwareFolder();
							if (!r) return;
							if (r.error) { toast(r.error, 'err'); return; }
							store.set('fwFolder', r.path);
							store.set('fwMode', 'local');
							reload();
						},
					}, 'Ordner wählen …')),
				status,
				el('div', { class: 'row' }, el('button', { onclick: reload, disabled: conn.kind === 'demo' }, 'Neu laden'),
					conn.kind === 'demo' ? el('span', { class: 'muted small' }, 'Im Demo-Modus gilt das Demo-Release.') : null)));

		const keyInp = el('input', { value: store.get('udsKey', ''), placeholder: '32 Hex-Zeichen, leer = Schlüssel aus dem Release', style: { width: '100%', fontFamily: 'var(--mono)' } });
		const keyNote = el('p', { class: 'muted small', style: { marginTop: '8px' } });
		const checkKey = () => {
			const v = keyInp.value.trim();
			if (!v) { keyNote.textContent = fw.manifest?.udsKey ? 'Leer: der Schlüssel aus dem Release wird benutzt.' : 'Leer: das Release enthält keinen Schlüssel – Schreiben und Flashen klappen nur, wenn das Gerät keinen verlangt.'; return true; }
			try { C.parseKey(v); keyNote.textContent = 'Eigener Schlüssel wird benutzt.'; return true; } catch (e) { keyNote.textContent = e.message; return false; }
		};
		keyInp.onchange = () => { if (checkKey()) store.set('udsKey', keyInp.value.trim()); };
		checkKey();
		const keyCard = el('div', { class: 'card' }, el('h2', {}, 'UDS-Schlüssel'),
			el('p', { class: 'sub' }, 'Für SecurityAccess (Firmware-Update, Einstellungen schreiben). Muss zum Schlüssel passen, mit dem die Firmware gebaut wurde.'),
			keyInp, keyNote);

		const theme = store.get('theme', 'dark');
		const miscCard = el('div', { class: 'card' }, el('h2', {}, 'Allgemein'),
			el('div', { class: 'set-row' }, el('b', {}, 'Darstellung'),
				el('div', { class: 'ctl' }, el('select', { onchange: (e) => { store.set('theme', e.target.value); document.documentElement.dataset.theme = e.target.value; } },
					el('option', { value: 'dark', selected: theme === 'dark' }, 'Dunkel'), el('option', { value: 'light', selected: theme === 'light' }, 'Hell'))), el('span')),
			el('div', { class: 'set-row' }, el('div', {}, el('b', {}, 'Automatisch verbinden'), el('div', { class: 'help' }, 'Beim Start mit dem schon freigegebenen Dongle verbinden.')),
				el('div', { class: 'ctl' }, el('input', { type: 'checkbox', checked: store.get('autoConnect', true), onchange: (e) => store.set('autoConnect', e.target.checked) })), el('span')),
			el('div', { class: 'set-row' }, el('div', {}, el('b', {}, 'SimHub'), el('div', { class: 'help' }, 'Den Dongle-Port kann nur ein Programm öffnen. Für die App SimHub schließen – oder in SimHub das RaceWheel-Plugin benutzen.')),
				el('span'), el('span')));

		node.replaceChildren(
			el('div', { class: 'page-head' }, el('div', {}, el('h1', {}, 'App'), el('p', {}, 'Einstellungen dieser Desktop-App (nicht des Lenkrads).'))),
			el('div', { class: 'stack' }, srcCard, keyCard, miscCard));
	};
	draw();
	return { node };
}
