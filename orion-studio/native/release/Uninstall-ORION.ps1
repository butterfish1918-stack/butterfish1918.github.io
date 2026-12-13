param([switch]$ConfirmRemoval)
$ErrorActionPreference='Stop'
$b=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'build.json') -Raw | ConvertFrom-Json
if($b.commit -cnotmatch '^[0-9a-f]{40}$'){throw 'Invalid build ID'}
$expected=Join-Path $env:LOCALAPPDATA ("ORION Studio\Releases\"+$b.commit)
if((Resolve-Path -LiteralPath $PSScriptRoot).Path -ine $expected){throw 'Run uninstall only from the installed release folder'}
if(-not $ConfirmRemoval){Write-Host "Would remove $expected and its versioned shortcut. Run with -ConfirmRemoval to proceed.";return}
# Remove only enumerated installed package files. Never recursively delete user data.
foreach($mode in @('Standalone','Integrated')){
 $dir=Join-Path $expected $mode
 $exe=Join-Path $dir 'ORION.exe'
 if(Test-Path -LiteralPath $exe){Remove-Item -LiteralPath $exe -Force}
 if((Test-Path -LiteralPath $dir) -and @(Get-ChildItem -LiteralPath $dir -Force).Count -eq 0){Remove-Item -LiteralPath $dir}
}
$link=Join-Path ([Environment]::GetFolderPath('Programs')) ("ORION Studio "+$b.commit.Substring(0,12)+".lnk")
if(Test-Path -LiteralPath $link){Remove-Item -LiteralPath $link -Force}
foreach($n in @('Install-ORION.ps1','Launch-ORION.ps1','Verify-ORION.ps1','Uninstall-ORION.ps1','WINDOWS-QUICKSTART.md','ACCEPTANCE-TESTS.md','OPERATING-MANUAL.md','RELEASE-GATES.md','RC-AUDIT.md','RC-ACCEPTANCE.md','SHA256.json','build.json')){
 $f=Join-Path $expected $n;if(Test-Path -LiteralPath $f){Remove-Item -LiteralPath $f -Force}
}
if(@(Get-ChildItem -LiteralPath $expected -Force).Count -eq 0){Remove-Item -LiteralPath $expected}
Write-Host 'Release files removed. User projects, archive, settings and diagnostics retained.'
