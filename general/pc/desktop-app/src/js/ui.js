/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// ui.js – kleine DOM-Helfer, Modal, Hinweise, Einstellungen der App

export const $ = (id) => document.getElementById(id);

/** el('div', {class: 'x', onclick}, kind1, 'text', …) */
export function el(tag, attrs = {}, ...kids) {
	const n = document.createElement(tag);
	for (const [k, v] of Object.entries(attrs || {})) {
		if (v == null || v === false) continue;
		if (k.startsWith('on') && typeof v === 'function') n.addEventListener(k.slice(2), v);
		else if (k === 'class') n.className = v;
		else if (k === 'style' && typeof v === 'object') Object.assign(n.style, v);
		else if (k === 'html') n.innerHTML = v;
		else if (k in n && typeof v !== 'string') n[k] = v;
		else n.setAttribute(k, v === true ? '' : v);
	}
	for (const c of kids.flat()) if (c != null && c !== false) n.append(c instanceof Node ? c : document.createTextNode(String(c)));
	return n;
}

export function toast(text, kind = '') {
	const t = el('div', { class: `toast ${kind}` }, text);
	$('toasts').append(t);
	setTimeout(() => t.remove(), kind === 'err' ? 7000 : 3500);
}

/** Modal; Ergebnis über close(value). Gibt {node, close, done: Promise} zurück */
export function modal(title, body, actions = []) {
	let resolve;
	const done = new Promise((r) => { resolve = r; });
	const close = (v) => { back.remove(); resolve(v); };
	const box = el('div', { class: 'card modal' },
		el('h2', {}, title),
		el('div', { style: { marginTop: '10px' } }, body),
		actions.length ? el('div', { class: 'actions' }, actions.map((a) =>
			el('button', { class: a.primary ? 'primary' : a.danger ? 'danger' : '', onclick: () => close(a.value) }, a.label))) : null);
	const back = el('div', { class: 'modal-back', onclick: (e) => { if (e.target === back) close(undefined); } }, box);
	$('modal-root').append(back);
	return { node: box, close, done };
}

export function confirmBox(title, text, okLabel = 'OK') {
	return modal(title, el('p', {}, text), [{ label: 'Abbrechen', value: false }, { label: okLabel, value: true, primary: true }]).done;
}

export function fmtAgo(ms) {
	if (ms < 1500) return 'gerade eben';
	if (ms < 60000) return `vor ${Math.round(ms / 1000)} s`;
	return `vor ${Math.round(ms / 60000)} min`;
}

export function vcmp(a, b) {
	const p = (v) => String(v || '').split(/[.-]/).map((x) => parseInt(x, 10) || 0);
	const x = p(a), y = p(b);
	for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] || 0) !== (y[i] || 0)) return (x[i] || 0) - (y[i] || 0);
	return 0;
}

/**
 * App-Einstellungen: im Hauptprozess gespeichert (desktop-settings.json), im Browser (Tests)
 * im localStorage.
 */
export class Store {
	constructor() { this.data = {}; }
	async load() {
		if (window.rwHost) this.data = (await window.rwHost.getSettings()) || {};
		else try { this.data = JSON.parse(localStorage.getItem('rw-desktop') || '{}'); } catch (e) { this.data = {}; }
	}
	get(k, d = null) { return k in this.data ? this.data[k] : d; }
	set(k, v) {
		this.data[k] = v;
		clearTimeout(this._t);
		this._t = setTimeout(() => {
			if (window.rwHost) window.rwHost.setSettings(this.data);
			else try { localStorage.setItem('rw-desktop', JSON.stringify(this.data)); } catch (e) { /* */ }
		}, 200);
	}
}
