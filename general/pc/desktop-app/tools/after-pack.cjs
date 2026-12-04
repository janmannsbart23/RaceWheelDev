/*
 * Copyright (c) 2024-2026 Jan Lenz
 * SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0
 *
 * Free for personal and other noncommercial use. Commercial use requires permission.
 * License: LICENSE.md in the repository root or https://polyformproject.org/licenses/noncommercial/1.0.0
 */

/*
 * afterPack-Hook für electron-builder: setzt Icon und Versionsinfo in RaceWheel.exe.
 *
 * electron-builder macht das normalerweise mit rcedit.exe, das auf Linux/macOS Wine braucht.
 * Deshalb ist "signAndEditExecutable" aus und das Bearbeiten läuft hier in reinem JavaScript
 * (resedit + png-to-ico). So baut "npm run dist" auf Windows, Linux und macOS gleich.
 */
const { readFileSync, writeFileSync } = require('node:fs');
const { join } = require('node:path');

module.exports = async function afterPack(context) {
	if (context.electronPlatformName !== 'win32') return;

	const ResEdit = await import('resedit');
	const pngToIco = (await import('png-to-ico')).default;

	const appInfo = context.packager.appInfo;
	const projectDir = context.packager.projectDir;
	const exePath = join(context.appOutDir, `${appInfo.productFilename}.exe`);

	const exe = ResEdit.NtExecutable.from(readFileSync(exePath));
	const res = ResEdit.NtExecutableResource.from(exe);

	// Icon: PNG -> ICO, ersetzt das Electron-Icon (Gruppe 1).
	const ico = ResEdit.Data.IconFile.from(await pngToIco(join(projectDir, 'src', 'assets', 'icon.png')));
	const groups = ResEdit.Resource.IconGroupEntry.fromEntries(res.entries);
	const iconId = groups.length ? groups[0].id : 1;
	const iconLang = groups.length ? groups[0].lang : 1033;
	ResEdit.Resource.IconGroupEntry.replaceIconsForResource(
		res.entries, iconId, iconLang, ico.icons.map((i) => i.data));

	// Versionsinfo
	const v = appInfo.version.split('.').map((n) => parseInt(n, 10) || 0);
	while (v.length < 4) v.push(0);
	const vi = ResEdit.Resource.VersionInfo.fromEntries(res.entries)[0]
		|| ResEdit.Resource.VersionInfo.createEmpty();
	vi.setFileVersion(v[0], v[1], v[2], v[3], 1033);
	vi.setProductVersion(v[0], v[1], v[2], v[3], 1033);
	vi.setStringValues({ lang: 1033, codepage: 1200 }, {
		FileDescription: 'RaceWheel',
		ProductName: appInfo.productName,
		CompanyName: appInfo.companyName || 'Jan Lenz',
		LegalCopyright: `Copyright © ${new Date().getFullYear()} Jan Lenz`,
		InternalName: 'RaceWheel',
		OriginalFilename: `${appInfo.productFilename}.exe`,
		FileVersion: appInfo.version,
		ProductVersion: appInfo.version,
	});
	vi.outputToResourceEntries(res.entries);

	res.outputResource(exe);
	writeFileSync(exePath, Buffer.from(exe.generate()));
	console.log(`  • Icon und Versionsinfo gesetzt  file=${exePath}`);
};
