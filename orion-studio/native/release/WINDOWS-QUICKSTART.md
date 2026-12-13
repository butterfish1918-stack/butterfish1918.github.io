# ORION Studio — Windows 1.0 RC1

This is an unsigned release candidate for disposable-data acceptance testing, not the final v1.0. Windows x64 is the current target. No macOS installer is supplied.

1. Download the ZIP and matching SHA-256 file from the same GitHub Actions artifact. Extract the ZIP. Compare its SHA-256 using `Get-FileHash -Algorithm SHA256 <zip>`. The checksum is not a publisher signature.
2. Launch `Integrated\ORION.exe` for the embedded composition interface. It requires the Microsoft WebView2 Evergreen runtime. Standalone is a fallback with native studio tools but no embedded composition editor. If Windows warns about an unsigned application, inspect the source and checksum before choosing whether to trust it.
3. Optional per-user installation: run `.\Install-ORION.ps1` in PowerShell from the extracted folder. It installs both variants into a commit-specific LocalAppData release directory and creates a versioned Start Menu shortcut. No elevation. Script policy may block execution; do not disable system-wide policy. Portable use is sufficient.
4. `.\Launch-ORION.ps1 -Mode Integrated -DiagnosticsOnly` records basic local diagnostics; omit DiagnosticsOnly to launch and record exit status. The script does not upload anything.
5. To uninstall an installed build, close ORION, run its Uninstall-ORION.ps1 with -ConfirmRemoval. Portable copies can be removed manually. Keep project folders, archives and backups outside release directories.

## First studio session
Open audio settings, select interface and output, start at 44.1 or 48 kHz and a conservative buffer, confirm playback at low monitoring volume. Open a test project, load one VST3, save to a separate project folder and reopen before recording important material. Use copies of existing projects. The current build has no native ASIO support; use the exposed Windows device types. RX/Ozone/T-RackS external archive processing uses WAV exchange. Plugins and external software are not bundled.

## Known limitations
Physical audio, MIDI, plugin compatibility, real optical-drive extraction, vinyl capture, and installed launch still require hands-on verification. Archive backups use non-cryptographic FNV-1a for ordinary corruption checks, not adversarial integrity. Package SHA-256 is separate. No automatic cloud sync, signed installer, or crash isolation guarantee. Existing projects should be backed up.

## Further documentation
Read OPERATING-MANUAL.md for studio workflows and troubleshooting, RELEASE-GATES.md for release criteria and ACCEPTANCE-TESTS.md for hands-on checks.

Copy RC-ACCEPTANCE.md outside the package before recording results. Check the exact candidate workflow and checksum; do not edit files inside the verified package.
