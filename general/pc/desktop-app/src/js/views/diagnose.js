/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * Diagnose – wie die Seite INFO am Display, aber für jedes Gerät:
 *   DID-Browser (Verzeichnis 0xFD00, alle Werte, schreiben), Funk-/CAN-Statistik, Fehlerspeicher,
 *   Neustart, Frame-Übersicht der Verbindung.
 */
import * as C from '../../shared/js/core.js';
import { el, toast, modal, confirmBox } from '../ui.js';
import { DEV, DEVICE_NAMES, KNOWN_DIDS, RADIO_DIDS, CAN_STATES } from '../catalog.js';
import { TYPE_INFO } from '../uds.js';

const ACCESS_TEXT = (a) => (a & 0x04 ? 'RW offen' : a & 0x02 ? 'RW' : 'R');

export function render(ctx) {
	const { conn } = ctx;
	const node = el('div');
	let selKey = null;
	let dir = null, values = new Map(), busy = false, auto = false, autoTimer = null, err = null;
	let dtcs = null;
	let disposed = false;
	const traceBody = el('tbody');

	const devs = () => (conn.connected ? conn.devices().filter((d) => d.type !== DEV.DONGLE) : []);
	const sel = () => devs().find((d) => d.key === selKey) || null;

	async function loadDir(force = false) {
		const d = sel();
		if (!d || busy) return;
		busy = true; err = null; draw();
		try {
			dir = await conn.uds.directory(d, { force });
			if (dir.unsupported) err = `Kein DID-Verzeichnis (${dir.error}). Ältere Firmware oder Gerät im Bootloader.`;
			await readValues();
		} catch (e) { err = e.message; }
		busy = false;
		draw();
	}

	async function readValues() {
		const d = sel();
		if (!d || !dir) return;
		const entries = dir.entries.filter((e) => e.access & 0x01);
		values = await conn.uds.read(d, entries);
	}

	function fmtValue(e, v) {
		if (v == null) return '–';
		if (e.did === 0x0002 || e.did === 0x0001 || e.did === 0x0017) {
			const n = Number(v);
			return `${(n >> 16) & 0xff}.${(n >> 8) & 0xff}.${n & 0xff}`;
		}
		if (e.did === 0x012b) return CAN_STATES[v] ?? String(v);
		if (typeof v === 'number' && !Number.isInteger(v)) return v.toFixed(3);
		return typeof v === 'boolean' ? (v ? 'ja' : 'nein') : String(v);
	}

	async function writeDid(e) {
		const d = sel();
		const inp = el('input', { value: String(values.get(e.did) ?? ''), style: { width: '100%' } });
		const m = modal(`0x${e.did.toString(16).toUpperCase().padStart(4, '0')} ${e.name} schreiben`,
			el('div', { class: 'stack' }, el('p', { class: 'muted' }, `Typ ${TYPE_INFO[e.type]?.id}, ${ACCESS_TEXT(e.access)}. Bool: 0/1.`), inp),
			[{ label: 'Abbrechen', value: null }, { label: 'Schreiben', value: 'ok', primary: true }]);
		setTimeout(() => inp.focus(), 0);
		if ((await m.done) !== 'ok') return;
		const raw = inp.value.trim();
		const v = TYPE_INFO[e.type]?.id === 'bool' ? raw === '1' || raw.toLowerCase() === 'true' : Number(raw);
		if (typeof v === 'number' && Number.isNaN(v)) { toast('Keine Zahl', 'err'); return; }
		try {
			await conn.uds.write(d, e.did, e.type, v);
			toast('Geschrieben', 'ok');
			await readValues(); draw();
		} catch (x) { toast(x.message, 'err'); }
	}

	async function readDtcs() {
		try { dtcs = await conn.uds.readDtcs(sel()); } catch (e) { dtcs = { error: e.message }; }
		draw();
	}

	function setAuto(on) {
		auto = on;
		clearInterval(autoTimer);
		if (on) autoTimer = setInterval(async () => { if (!busy && dir) { try { await readValues(); draw(); } catch (e) { /* */ } } }, 1000);
	}

	function drawTrace() {
		const rows = [...conn.live.byId.entries()].sort((a, b) => a[0] - b[0]).map(([id, s]) =>
			el('tr', {},
				el('td', {}, s.ext ? id.toString(16).toUpperCase().padStart(8, '0') : id.toString(16).toUpperCase().padStart(3, '0')),
				el('td', { class: 'num' }, String(s.count)),
				el('td', {}, C.hex(s.data || [])),
				el('td', { class: 'muted' }, `${Math.round((Date.now() - s.last) / 100) / 10} s`)));
		traceBody.replaceChildren(...rows);
	}

	function draw() {
		if (disposed) return;
		if (!conn.connected) {
			node.replaceChildren(el('div', { class: 'card empty' }, el('b', {}, 'Nicht verbunden'), 'Für die Diagnose den Dongle verbinden.'));
			return;
		}
		const list = devs();
		if (!selKey && list.length) { selKey = list[0].key; queueMicrotask(() => loadDir()); }
		const d = sel();
		const tabs = el('div', { class: 'row', style: { marginBottom: '14px' } }, list.map((x) => el('button', {
			class: x.key === selKey ? 'primary' : '',
			onclick: () => { if (busy) return; selKey = x.key; dir = null; values = new Map(); dtcs = null; err = null; loadDir(); },
		}, `${DEVICE_NAMES[x.type]} ${x.version}`)));

		const radio = d && d.type === DEV.ESP && dir ? RADIO_DIDS.filter((r) => dir.byDid.has(r)) : [];
		const radioCard = radio.length ? el('div', { class: 'card' }, el('h2', {}, 'Funk und CAN (Lenkrad-ESP)'),
			el('p', { class: 'sub' }, 'Zähler seit dem Start. „Verloren“ und „fehlgeschlagen“ sollten klein bleiben.'),
			el('div', { class: 'stat-grid' }, radio.map((r) => el('div', { class: 'stat' },
				el('small', {}, KNOWN_DIDS[r] || dir.byDid.get(r).name), el('b', {}, fmtValue(dir.byDid.get(r), values.get(r))))))) : null;

		const dirCard = el('div', { class: 'card' },
			el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'Datenkennungen (DIDs)'),
				el('label', { class: 'row', style: { gap: '6px' } }, el('input', { type: 'checkbox', checked: auto, onchange: (e) => setAuto(e.target.checked) }), 'jede Sekunde'),
				el('button', { class: 'small', disabled: busy || !d, onclick: () => loadDir(true) }, busy ? 'Lese …' : 'Neu lesen')),
			el('p', { class: 'sub' }, dir && !dir.unsupported ? `${dir.entries.length} Einträge im Verzeichnis des Geräts` : 'Liest das DID-Verzeichnis (0xFD00) des Geräts.'),
			err ? el('div', { class: 'note warn' }, err) : null,
			dir && dir.entries.length ? el('table', {},
				el('thead', {}, el('tr', {}, ['DID', 'Name', 'Typ', 'Zugriff', 'Wert', ''].map((h) => el('th', {}, h)))),
				el('tbody', {}, dir.entries.map((e) => el('tr', {},
					el('td', { class: 'mono' }, `0x${e.did.toString(16).toUpperCase().padStart(4, '0')}`),
					el('td', {}, e.name, KNOWN_DIDS[e.did] ? el('div', { class: 'muted small' }, KNOWN_DIDS[e.did]) : null),
					el('td', { class: 'muted' }, TYPE_INFO[e.type]?.id || e.type),
					el('td', { class: 'muted' }, ACCESS_TEXT(e.access)),
					el('td', { class: 'mono' }, fmtValue(e, values.get(e.did))),
					el('td', {}, e.access & 0x02 ? el('button', { class: 'small', onclick: () => writeDid(e) }, 'Schreiben') : null))))) : null);

		const dtcCard = el('div', { class: 'card' },
			el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'Fehlerspeicher'),
				el('button', { class: 'small', disabled: !d, onclick: readDtcs }, 'Lesen'),
				el('button', {
					class: 'small danger', disabled: !d,
					onclick: async () => { if (await confirmBox('Fehlerspeicher löschen', 'Alle Einträge im Gerät löschen?', 'Löschen')) { try { await conn.uds.clearDtcs(sel()); toast('Gelöscht', 'ok'); readDtcs(); } catch (e) { toast(e.message, 'err'); } } },
				}, 'Löschen'),
				el('button', {
					class: 'small', disabled: !d,
					onclick: async () => { if (await confirmBox('Neustart', `${DEVICE_NAMES[d.type]} neu starten?`, 'Neu starten')) { try { await conn.uds.reset(d); toast('Neustart ausgelöst', 'ok'); } catch (e) { toast(e.message, 'err'); } } },
				}, 'Gerät neu starten')),
			dtcs == null ? el('p', { class: 'muted' }, 'Noch nicht gelesen.')
				: dtcs.error ? el('div', { class: 'note warn' }, dtcs.error)
					: !dtcs.length ? el('div', { class: 'note ok' }, 'Keine Einträge.')
						: el('table', {}, el('thead', {}, el('tr', {}, el('th', {}, 'Code'), el('th', {}, 'Status'))),
							el('tbody', {}, dtcs.map((x) => el('tr', {}, el('td', { class: 'mono' }, `0x${x.code.toString(16).toUpperCase().padStart(6, '0')}`),
								el('td', { class: 'mono' }, `0x${x.status.toString(16).toUpperCase().padStart(2, '0')}`))))));

		const dd = conn.live.dongleDiag;
		const traceCard = el('div', { class: 'card' },
			el('h2', {}, 'Verbindung'),
			el('p', { class: 'sub' }, `SLCAN: ${conn.link.stats.tx} gesendet, ${conn.link.stats.rx} empfangen, ${conn.link.stats.txErr} Fehler, ${conn.link.stats.ackTimeout} ohne Quittung`
				+ (dd ? ` · Dongle: ${dd.usbDropped} USB-Frames verworfen, ${dd.slcanErr} SLCAN-Fehler, längste Schleife ${dd.maxLoopMs} ms` : '')),
			el('div', { class: 'trace' }, el('table', {}, el('thead', {}, el('tr', {}, ['ID', 'Anzahl', 'Letzte Daten', 'Zuletzt'].map((h) => el('th', {}, h)))), traceBody)));
		drawTrace();

		node.replaceChildren(
			el('div', { class: 'page-head' }, el('div', {}, el('h1', {}, 'Diagnose'), el('p', {}, 'Werte, Zähler und Fehlerspeicher der Geräte – wie die Seite INFO am Display.'))),
			list.length ? tabs : el('div', { class: 'note', style: { marginBottom: '14px' } }, 'Noch keine Geräte gefunden.'),
			el('div', { class: 'stack' }, radioCard, dirCard, dtcCard, traceCard));
	}

	draw();
	return {
		node,
		update: (why) => { if (why === 'tick') drawTrace(); if (why === 'devices' && !selKey) draw(); },
		dispose: () => { disposed = true; setAuto(false); },
	};
}
