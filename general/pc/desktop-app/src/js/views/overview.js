/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// Übersicht: erkanntes Lenkrad, Geräte mit Versionen, Dongle/Funk
import { el, vcmp, fmtAgo } from '../ui.js';
import { DEV, DEVICE_NAMES } from '../catalog.js';

const ICONS = { [DEV.STM]: '▣', [DEV.ESP]: '◈', [DEV.DONGLE]: '⌁', [DEV.DISPLAY]: '▭' };

export function render(ctx) {
	const { conn, fw } = ctx;
	const node = el('div');

	const draw = () => {
		if (!conn.connected) {
			node.replaceChildren(el('div', { class: 'card empty' },
				el('b', {}, 'Kein Dongle verbunden'),
				el('p', {}, 'Dongle an den PC stecken, Lenkrad einschalten. SimHub vorher schließen – den Port kann immer nur ein Programm öffnen.'),
				el('div', { class: 'row' },
					el('button', { class: 'primary', onclick: () => ctx.connectDongle() }, 'Dongle verbinden'),
					el('button', { onclick: () => ctx.startDemo() }, 'Demo ohne Hardware'),
					el('button', { onclick: () => ctx.nav('firmware') }, 'USB-Erstinstallation'))));
			return;
		}
		const L = conn.live;
		const w = conn.wheel();
		const devs = conn.devices();
		const updates = devs.filter((d) => !d.bootloader && fw.productsFor(d, w, conn.stmVariant)[0]
			&& vcmp(fw.productsFor(d, w, conn.stmVariant)[0].version, d.version) > 0);

		const wheelCard = el('div', { class: 'card' },
			el('h3', {}, 'Lenkrad'),
			el('h1', { style: { margin: '6px 0 4px' } }, w ? w.name : 'unbekannt'),
			el('p', { class: 'muted' }, w ? [w.display ? 'Display' : 'ohne Display', w.analogClutch ? ' · analoge Kupplungswippen' : '', w.ledSlots ? ' · Tasten-LEDs' : ''].join('')
				: 'Das Lenkrad meldet seine Variante mit 0x401, sobald es läuft.'),
			el('dl', { class: 'kv', style: { marginTop: '14px' } },
				el('dt', {}, 'Bitepoint'), el('dd', {}, L.clutch ? `${L.clutch.bite} %` : '–'),
				el('dt', {}, 'Kupplung'), el('dd', {}, L.clutch ? `${L.clutch.combined} %` : '–'),
				el('dt', {}, 'Letztes Lebenszeichen'), el('dd', {}, L.clutch ? fmtAgo(Date.now() - L.clutch.at) : '–')),
			el('div', { class: 'row', style: { marginTop: '16px' } },
				el('button', { onclick: () => ctx.nav('settings') }, 'Einstellungen'),
				el('button', { onclick: () => ctx.nav('livetest') }, 'Tasten testen')));

		const D = L.dongle;
		const dongleCard = el('div', { class: 'card' },
			el('h3', {}, 'Dongle & Funk'),
			el('dl', { class: 'kv', style: { marginTop: '10px' } },
				el('dt', {}, 'Funk'), el('dd', {}, conn.dongleFresh() ? el('span', { class: `chip ${D.radioOk ? 'ok' : 'err'}` }, D.radioOk ? 'verbunden' : 'kein Lenkrad in Reichweite') : '–'),
				el('dt', {}, 'Lenkrad-MAC'), el('dd', { class: 'mono' }, D?.wheelMac || '–'),
				el('dt', {}, 'Dongle-MAC'), el('dd', { class: 'mono' }, L.dongleInfo?.mac || '–'),
				el('dt', {}, 'Dongle-Firmware'), el('dd', {}, L.dongleInfo ? `Hauptversion ${L.dongleInfo.fwMajor}, Schema ${L.dongleInfo.schema}` : '–'),
				el('dt', {}, 'Frames/s'), el('dd', {}, String(L.framesPerSec))),
			el('p', { class: 'muted small', style: { marginTop: '12px' } }, 'Der Dongle selbst wird nur per USB aktualisiert (Firmware → USB-Installation).'));

		const devCard = el('div', { class: 'card' },
			el('div', { class: 'row' }, el('h2', { class: 'grow' }, 'Geräte'),
				updates.length ? el('button', { class: 'primary small', onclick: () => ctx.nav('firmware') }, `${updates.length} Update${updates.length > 1 ? 's' : ''} verfügbar`) : null),
			el('p', { class: 'sub' }, fw.manifest ? `Vergleich mit ${fw.label}` : `Firmware-Quelle: ${fw.error || fw.label}`),
			devs.length ? devs.map((d) => {
				const prod = fw.productsFor(d, w, conn.stmVariant)[0];
				const newer = prod && vcmp(prod.version, d.version) > 0;
				return el('div', { class: 'dev' },
					el('div', { class: 'dev-ico' }, ICONS[d.type] || '?'),
					el('div', { class: 'grow' },
						el('b', {}, DEVICE_NAMES[d.type] || `Typ ${d.type}`),
						el('span', { class: 'muted small' }, `Nr. ${d.nr} · UDS 0x${d.reqId.toString(16).toUpperCase()}${d.probed ? ' · ohne Heartbeat' : ''}`)),
					el('span', { class: 'mono' }, d.version),
					d.bootloader ? el('span', { class: 'chip warn' }, 'im Bootloader')
						: newer ? el('span', { class: 'chip info' }, `neu: ${prod.version}`)
							: prod ? el('span', { class: 'chip ok' }, 'aktuell') : el('span', { class: 'chip' }, 'kein Paket'));
			}) : el('div', { class: 'empty' }, el('b', {}, 'Noch keine Geräte gefunden'), 'Lenkrad eingeschaltet und in Reichweite? Die Geräte melden sich jede Sekunde.'));

		node.replaceChildren(
			el('div', { class: 'page-head' }, el('div', {}, el('h1', {}, 'Übersicht'), el('p', {}, 'Was gerade verbunden ist.'))),
			el('div', { class: 'grid c2' }, wheelCard, dongleCard),
			el('div', { style: { height: '16px' } }),
			devCard);
	};
	draw();
	return { node, update: draw };
}
