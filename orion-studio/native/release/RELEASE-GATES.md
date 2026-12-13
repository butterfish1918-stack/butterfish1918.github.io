# ORION Studio — v1.0 release gates

Release status: release candidate, not final. The package includes a commit-specific RC-ACCEPTANCE.md record. No final release designation without evidence tied to the exact candidate commit.

## Candidate checklist

| Gate | Required evidence | Blocking condition |
|---|---|---|
| G1 Native regression | Linux and Windows core and production-workflow tests pass | Any failed or skipped required test |
| G2 Distribution | Both Windows variants compile; ZIP and setup SHA-256 verify; graphical setup installation/upgrade/uninstall smoke test passes | Missing executable or package failure |
| G3 Installation | P01–P04 on a clean Windows user account | Launch, installation, removal or preservation failure |
| G4 Audio | A01–A03 plus disconnect test A04 | Lost audio, unreported dropout, faulty recording accepted |
| G5 Plugins | V01–V03 using representative installed VST3s | Unrecoverable project or lost state |
| G6 Production | S01–S05 with integrated GUI and saved fixtures | Wrong routing, misaligned take, lost work |
| G7 Archive | R01–R06 on real devices and disposable copies | Original altered, corrupt output accepted |
| G8 Stability | L01 long session, measured callback deadline and dropout record | Reproducible crash, sustained dropout at tested supported settings |
| G9 Documentation | Manual reviewed against tested build; known limitations recorded | Dangerous or materially misleading instructions |

Record exact commit, package checksum, OS, interface/driver, plugin versions, sample rate/buffer, test ID, result, evidence, defect and workaround. Untested = BLOCKED, not PASS. CI success does not substitute for hands-on evidence. For private preview distribution label unresolved gates and avoid sole-copy recordings. For final release all required gates must pass; unsupported scope may be explicitly excluded only by a documented release decision, not silently skipped.

Severity: P0 data loss or original corruption; P1 crash or core workflow blocked; P2 significant but recoverable defect; P3 cosmetic/documentation. P0/P1 block final release. Retest fixes on the actual candidate. Retain prior verified package and independent project backups.

## Recommended test order

Install and launch → internal audio → external interface → one trusted plugin → layered arrangement and dry/wet print → reopen project → safe recovery → tape reduction → archival capture/restore/export → long session. Test on disposable data throughout.
