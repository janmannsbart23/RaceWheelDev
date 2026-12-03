/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * app.js – Rahmen der Oberfläche: Verbindung, Kopfzeile, Navigation zwischen den Seiten
 * Jede Seite (views/*.js) exportiert render(ctx) -> { node, update?(), dispose?() }.
 */
import { $, el, toast, modal, Store } from './ui.js';
import { Connection } from './connection.js';
import { FirmwareSource } from './firmware-source.js';
import { DEVICE_NAMES } from './catalog.js';
import { createSimulator } from './sim.js';
import * as overview from './views/overview.js';
import * as firmware from './views/firmware.js';
import * as livetest from './views/livetest.js';
import * as settings from './views/settings.js';
import * as diagnose from './views/diagnose.js';
import * as appView from './views/appsettings.js';

const VIEWS = { overview, firmware, livetest, settings, diagnose, app: appView };

const store = new Store();
const conn = new Connection(store);
const fw = new FirmwareSource(store);
conn.fw = fw;
const ctx = { conn, store, fw, nav: (v) => show(v), refreshHeader: () => header(), busy: false, connectDongle: () => connectDongle(), startDemo: () => startDemo() };
window.rw = ctx;   // für die Fehlersuche in den DevTools

let current = null;
let currentName = 'overview';

function show(name) {
	if (current?.dispose) current.dispose();
	currentName = name;
	for (const b of $('nav').children) b.classList.toggle('active', b.dataset.view === name);
	current = VIEWS[name].render(ctx);
	$('view').replaceChildren(current.node);
	store.set('lastView', name);
}

for (const b of $('nav').children) b.onclick = () => { if (!ctx.busy) show(b.dataset.view); else toast('Erst das laufende Update abwarten'); };

// ---------------------------------------------------------------- Kopfzeile
function header() {
	const L = conn.live;
	const dot = $('conn-dot');
	const chips = [];
	if (!conn.connected) {
		dot.className = 'dot';
		$('conn-title').textContent = 'Nicht verbunden';
		$('conn-sub').textContent = 'Dongle per USB anstecken (SimHub vorher schließen)';
		$('btn-connect').textContent = 'Verbinden';
		$('btn-demo').hidden = false;
	} else {
		const radio = conn.dongleFresh() && L.dongle.radioOk;
		const wheelLive = conn.wheelFresh() || conn.devices().length > 0;
		dot.className = `dot ${wheelLive ? 'ok' : radio ? 'warn' : 'err'}`;
		$('conn-title').textContent = conn.kind === 'demo' ? 'Demo-Modus' : 'Dongle verbunden';
		$('conn-sub').textContent = wheelLive ? 'Lenkrad antwortet' : radio ? 'Funk ok, Lenkrad meldet sich nicht' : 'Warte auf den Dongle-Status …';
		$('btn-connect').textContent = 'Trennen';
		$('btn-demo').hidden = true;
		chips.push(el('span', { class: 'chip' }, `${L.framesPerSec} Frames/s`));
		if (L.dongleInfo) chips.push(el('span', { class: 'chip' }, `Dongle FW ${L.dongleInfo.fwMajor}`));
		for (const d of conn.devices()) {
			chips.push(el('span', { class: `chip ${d.bootloader ? 'warn' : d.stale ? 'err' : 'ok'}` },
				`${DEVICE_NAMES[d.type] || `Typ ${d.type}`} ${d.version}${d.bootloader ? ' · Bootloader' : ''}`));
		}
	}
	$('top-chips').replaceChildren(...chips);
	const w = conn.wheel();
	const badge = $('wheel-badge');
	if (w) {
		badge.className = 'wheel-badge';
		badge.replaceChildren(w.name, el('small', {}, w.display ? 'mit Display' : 'ohne Display'));
	} else {
		badge.className = 'wheel-badge muted';
		badge.replaceChildren(conn.connected ? 'Lenkrad wird gesucht …' : 'Kein Lenkrad');
	}
}

conn.addEventListener('state', () => { header(); show(currentName); });
conn.addEventListener('devices', () => { header(); current?.update?.('devices'); });
conn.addEventListener('tick', () => { header(); current?.update?.('tick'); });
conn.addEventListener('log', (e) => toast(e.detail, 'err'));

// ---------------------------------------------------------------- Portauswahl (Electron)
/** Zeigt die Liste, die Electron bei requestPort() liefert. hint(port) markiert Vorschläge. */
let portHint = () => false;
if (window.rwHost) {
	window.rwHost.onSerialPorts((ports) => {
		if (!ports.length) {
			window.rwHost.chooseSerialPort('');
			toast('Kein serieller Port gefunden – Dongle angesteckt?', 'err');
			return;
		}
		const m = modal('Port wählen', el('div', {},
			el('p', { class: 'muted' }, 'Der Dongle meldet sich als „USB JTAG/serial debug unit“ oder „USB Serial Device“ (Espressif, VID 303A).'),
			el('div', { class: 'port-list' }, ports.map((p) => el('button', {
				class: portHint(p) ? 'hint' : '',
				onclick: () => { m.close(); window.rwHost.chooseSerialPort(p.portId); },
			}, el('span', {}, el('b', {}, p.portName || p.portId), ' ', el('span', { class: 'muted' }, p.displayName || '')),
			el('span', { class: 'muted small' }, p.vendorId ? `VID ${Number(p.vendorId).toString(16).toUpperCase().padStart(4, '0')}` : ''))))),
		[{ label: 'Abbrechen', value: 'cancel' }]);
		m.done.then((v) => { if (v !== undefined || true) window.rwHost.chooseSerialPort(''); });
	});
}
export function setPortHint(fn) { portHint = fn; }
ctx.setPortHint = setPortHint;

async function connectDongle() {
	if (!('serial' in navigator)) { toast('Web Serial ist nicht verfügbar', 'err'); return; }
	portHint = (p) => p.vendorId === 0x303a;
	let port;
	try {
		port = await navigator.serial.requestPort();
	} catch (e) { return; }
	try {
		await conn.connectSerial(port);
		toast('Dongle verbunden', 'ok');
	} catch (e) {
		toast(`Port lässt sich nicht öffnen: ${e.message}. Läuft SimHub oder der Web-Flasher noch?`, 'err');
		try { await port.close(); } catch (x) { /* */ }
	}
}

async function startDemo() {
	const m = modal('Demo-Modus', el('div', { class: 'stack' },
		el('p', {}, 'Ein simuliertes Lenkrad mit Dongle – zum Ausprobieren der App ohne Hardware. Einstellungen, Live-Test, Diagnose und Updates funktionieren wie mit echter Hardware, nur nichts davon landet auf einem Gerät.'),
		el('p', { class: 'muted small' }, 'Die Einstellungs-DIDs und 0x2C/0x2A kann das simulierte Rad schon; die echte Firmware braucht dafür die neuen Libraries (ESP32_Library 2.5.0 / STM32_Library 1.2.0) und die DIDs aus docs/settings-dids.md.')),
	[{ label: 'Abbrechen', value: 0 }, { label: 'BasicGT3', value: 1 }, { label: 'AdvancedGT3', value: 2 }, { label: 'ADW Clutch', value: 5, primary: true }]);
	const v = await m.done;
	if (!v) return;
	fw.loadDemo();
	await conn.connectDemo(createSimulator, v);
}

$('btn-connect').onclick = async () => {
	if (ctx.busy) { toast('Erst das laufende Update abwarten'); return; }
	if (conn.connected) {
		const wasDemo = conn.kind === 'demo';
		await conn.disconnect();
		if (wasDemo) await fw.load();
	} else await connectDongle();
};
$('btn-demo').onclick = () => startDemo();

// ---------------------------------------------------------------- Start
(async () => {
	await store.load();
	document.documentElement.dataset.theme = store.get('theme', 'dark');
	if (window.rwHost) {
		const info = await window.rwHost.info();
		$('app-version').textContent = `Desktop ${info.version}`;
	}
	const demo = new URLSearchParams(location.search).get('demo');
	if (demo) {
		fw.loadDemo();
		await conn.connectDemo(createSimulator, Number(demo) > 1 ? Number(demo) : 5);
	} else {
		await fw.load();
		// schon freigegebener Dongle (Espressif) -> direkt verbinden
		if ('serial' in navigator && store.get('autoConnect', true)) {
			const ports = (await navigator.serial.getPorts()).filter((p) => p.getInfo().usbVendorId === 0x303a);
			if (ports.length === 1) {
				try { await conn.connectSerial(ports[0]); } catch (e) { /* belegt: Nutzer verbindet selbst */ }
			}
		}
	}
	header();
	show(VIEWS[store.get('lastView')] ? store.get('lastView') : 'overview');
})();
