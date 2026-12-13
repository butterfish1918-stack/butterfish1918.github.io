# ORION distribution and update policy

Release identity is defined in release/VERSION. The desktop reads this at build time; the portable and graphical setup packages use the same value. To distribute a new release candidate, bump this version before committing the release. Successful CI builds produce both the setup executable and checksum; the publication job creates a namespaced GitHub prerelease tag and does not replace an existing release. The checker reads only this repository's release list and accepts valid numeric versions with the expected setup and checksum assets. Other projects' releases are ignored.

Updates are full application replacements using a fixed Inno Setup AppId and previous installation directory, not arbitrary runtime code injection. New compiled features and bundled resources arrive as part of a new version. Save and exit before updating. Projects and application data are stored separately; the installer has no wildcard deletion of user data. A previous installer can be retained for manual rollback, but newer project formats may not reopen in an older version. Back up before updating.

Future optional content packs should use a separate data-only catalogue with schema/version compatibility, checksums, staging and explicit installation; they must not execute untrusted code. Neither content-pack downloading nor unattended updates are implemented in RC2.

The installer is unsigned. The release checksum is integrity evidence, not publisher authentication. The release is public, but no user recordings or personal settings are published. CI verifies files, reinstall and uninstall; cross-version upgrade, live GUI and audio-device validation still require hands-on tests. 
