/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * main.js – Electron-Hauptprozess der RaceWheel-Desktop-App
 *
 * - liefert die Oberfläche über app://ui/ aus (sicherer Kontext für Web Serial, ES-Module)
 * - app://fw/<datei> liest aus dem gewählten lokalen Firmware-Ordner (manifest.json + Binaries)
 * - Web-Serial-Portauswahl: Electron fragt über "select-serial-port", die Oberfläche zeigt die Liste
 */
'use strict';

const { app, BrowserWindow, ipcMain, dialog, protocol, net, session, shell } = require('electron');
const path = require('node:path');
const fs = require('node:fs');
const { pathToFileURL } = require('node:url');

const UI_ROOT = path.join(__dirname, 'src');
const SETTINGS_FILE = () => path.join(app.getPath('userData'), 'desktop-settings.json');

protocol.registerSchemesAsPrivileged([
	{ scheme: 'app', privileges: { standard: true, secure: true, supportFetchAPI: true, corsEnabled: true } },
]);

let firmwareRoot = null;       // lokaler Firmware-Ordner (enthält manifest.json)
let pendingPortCallback = null;
let win = null;

function loadSettings() {
	try { return JSON.parse(fs.readFileSync(SETTINGS_FILE(), 'utf8')); } catch (e) { return {}; }
}
function saveSettings(s) {
	try { fs.writeFileSync(SETTINGS_FILE(), JSON.stringify(s, null, 2)); } catch (e) { /* nicht kritisch */ }
}

/** Pfad unterhalb von root auflösen, nichts außerhalb zulassen */
function safeJoin(root, rel) {
	const p = path.resolve(root, decodeURIComponent(rel));
	if (p !== root && !p.startsWith(root + path.sep)) return null;
	return p;
}

function registerProtocol() {
	protocol.handle('app', async (req) => {
		const url = new URL(req.url);
		const rel = url.pathname.replace(/^\/+/, '');
		let file = null;
		if (url.host === 'ui') file = safeJoin(UI_ROOT, rel || 'index.html');
		else if (url.host === 'fw' && firmwareRoot) file = safeJoin(firmwareRoot, rel);
		if (!file || !fs.existsSync(file) || fs.statSync(file).isDirectory()) {
			return new Response('not found', { status: 404 });
		}
		return net.fetch(pathToFileURL(file).toString());
	});
}

function setupSerial(ses) {
	ses.setPermissionCheckHandler((wc, permission) => permission === 'serial');
	ses.setDevicePermissionHandler((details) => details.deviceType === 'serial');
	ses.on('select-serial-port', (event, portList, webContents, callback) => {
		event.preventDefault();
		if (pendingPortCallback) pendingPortCallback('');
		pendingPortCallback = callback;
		webContents.send('serial:ports', portList.map((p) => ({
			portId: p.portId,
			portName: p.portName,
			displayName: p.displayName,
			vendorId: p.vendorId ? parseInt(p.vendorId, 16) || p.vendorId : null,
			productId: p.productId ? parseInt(p.productId, 16) || p.productId : null,
		})));
	});
}

function createWindow() {
	const s = loadSettings();
	win = new BrowserWindow({
		width: s.bounds?.width || 1320,
		height: s.bounds?.height || 860,
		x: s.bounds?.x, y: s.bounds?.y,
		minWidth: 1080, minHeight: 680,
		backgroundColor: '#0f1115',
		title: 'RaceWheel',
		icon: path.join(UI_ROOT, 'assets', 'icon.png'),
		autoHideMenuBar: true,
		webPreferences: {
			preload: path.join(__dirname, 'preload.cjs'),
			contextIsolation: true,
			nodeIntegration: false,
			sandbox: true,
		},
	});
	win.on('close', () => { saveSettings({ ...loadSettings(), bounds: win.getBounds() }); });
	// externe Links im Browser öffnen, nie in der App
	win.webContents.setWindowOpenHandler(({ url }) => {
		if (/^https:\/\//.test(url)) shell.openExternal(url);
		return { action: 'deny' };
	});
	win.webContents.on('will-navigate', (e, url) => { if (!url.startsWith('app://ui/')) e.preventDefault(); });
	const demo = process.argv.includes('--demo') ? '?demo=1' : '';
	win.loadURL(`app://ui/index.html${demo}`);
}

ipcMain.on('serial:choose', (_e, portId) => {
	if (pendingPortCallback) { pendingPortCallback(portId || ''); pendingPortCallback = null; }
});

ipcMain.handle('fw:pickFolder', async () => {
	const r = await dialog.showOpenDialog(win, {
		title: 'Firmware-Ordner wählen (enthält manifest.json)',
		properties: ['openDirectory'],
	});
	if (r.canceled || !r.filePaths.length) return null;
	return setFirmwareRoot(r.filePaths[0]);
});
ipcMain.handle('fw:setFolder', (_e, dir) => setFirmwareRoot(dir));
ipcMain.handle('fw:pickFile', async (_e, filters) => {
	const r = await dialog.showOpenDialog(win, { title: 'Firmware-Datei wählen', properties: ['openFile'], filters });
	if (r.canceled || !r.filePaths.length) return null;
	const p = r.filePaths[0];
	return { name: path.basename(p), data: new Uint8Array(fs.readFileSync(p)) };
});
ipcMain.handle('settings:get', () => loadSettings().app || {});
ipcMain.handle('settings:set', (_e, appSettings) => { saveSettings({ ...loadSettings(), app: appSettings }); return true; });
ipcMain.handle('app:info', () => ({ version: app.getVersion(), electron: process.versions.electron, platform: process.platform }));

function setFirmwareRoot(dir) {
	if (!dir) { firmwareRoot = null; return null; }
	// akzeptiert den Ordner mit manifest.json oder dessen Elternordner (Flasher-Repo: firmware/manifest.json)
	const candidates = [dir, path.join(dir, 'firmware')];
	const hit = candidates.find((d) => fs.existsSync(path.join(d, 'manifest.json')));
	if (!hit) return { error: 'Keine manifest.json in diesem Ordner (oder darunter in firmware/) gefunden.' };
	firmwareRoot = path.resolve(hit);
	return { path: firmwareRoot };
}

app.whenReady().then(() => {
	registerProtocol();
	setupSerial(session.defaultSession);
	createWindow();
	app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) createWindow(); });
});
app.on('window-all-closed', () => { if (process.platform !== 'darwin') app.quit(); });
