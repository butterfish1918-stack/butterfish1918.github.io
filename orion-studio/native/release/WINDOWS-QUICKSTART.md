# ORION Studio — Windows installation and updates

**Recommended:** Download the Windows x64 Setup.exe and matching SHA-256 from the [ORION release page](https://github.com/butterfish1918-stack/butterfish1918.github.io/releases). Double-click the installer, follow the wizard, and launch ORION Studio from the Start Menu. No administrator privileges or PowerShell commands are required. The installer is unsigned; verify the download against the supplied checksum and inspect the release source before trusting it. The integrated edition requires Microsoft WebView2 Evergreen runtime. The native-only fallback and manual are installed alongside it.

## Updating
Save projects and stop recording. Use Session → Check updates. If a newer published version is available, choose Download update. ORION downloads the setup into a separate staging folder and verifies its exact published size and SHA-256. You may cancel while downloading. When Install update appears, save your project and finish archive operations; click Install update and confirm Install and exit. ORION closes and launches the setup wizard. The same installer identity and directory are reused. The unsigned installer remains subject to Windows trust prompts. No silent installation or unattended updates. New studio functionality, workspaces and fixes ship as complete application updates. Projects, external plugins, archives, application data and backups remain separate. Use Windows Settings → Apps to uninstall. Keep a separate backup of valuable material and a previous installer; rollback can require an older compatible project snapshot.

## Portable fallback
The optional verified ZIP remains available in CI artifacts, with Integrated and Standalone executables and the earlier PowerShell utilities. Use these only if the graphical installer is unsuitable. No need to extract nested ZIPs for ordinary installation.

## First session
Use a disposable arrangement. Select the actual audio device, begin at 44.1/48 kHz and 256–512 samples if supported, lower monitoring gain, test internal instruments, then a trusted VST3 and save/reopen the session. No native ASIO yet. Third-party plugins and WebView2 are not bundled. See OPERATING-MANUAL.md and ACCEPTANCE-TESTS.md. RC builds are not final releases.
