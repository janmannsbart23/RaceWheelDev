/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

// preload.cjs – schmale Brücke zwischen Oberfläche und Hauptprozess (kein Node in der Oberfläche)
const { contextBridge, ipcRenderer } = require('electron');

contextBridge.exposeInMainWorld('rwHost', {
	/** cb(ports): Electron möchte, dass der Nutzer einen seriellen Port wählt */
	onSerialPorts: (cb) => {
		const h = (_e, ports) => cb(ports);
		ipcRenderer.on('serial:ports', h);
		return () => ipcRenderer.removeListener('serial:ports', h);
	},
	chooseSerialPort: (portId) => ipcRenderer.send('serial:choose', portId || ''),
	pickFirmwareFolder: () => ipcRenderer.invoke('fw:pickFolder'),
	setFirmwareFolder: (dir) => ipcRenderer.invoke('fw:setFolder', dir),
	pickFirmwareFile: (filters) => ipcRenderer.invoke('fw:pickFile', filters),
	getSettings: () => ipcRenderer.invoke('settings:get'),
	setSettings: (s) => ipcRenderer.invoke('settings:set', s),
	info: () => ipcRenderer.invoke('app:info'),
});
