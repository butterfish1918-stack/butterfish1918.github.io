param([ValidateSet('Integrated','Standalone')][string]$Mode='Integrated',[switch]$NoShortcut)
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'Verify-ORION.ps1')
$build=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'build.json') -Raw | ConvertFrom-Json
if($build.commit -cnotmatch '^[a-f0-9]{40}$'){throw 'Invalid build ID'}
$base=Join-Path $env:LOCALAPPDATA 'ORION Studio\Releases'
$dest=Join-Path $base $build.commit
if(Test-Path -LiteralPath $dest){throw 'This build is already installed. Launch from existing folder or uninstall first.'}
New-Item -ItemType Directory -Path $base -Force | Out-Null
$stage=Join-Path $base ('.stage-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $stage | Out-Null
try{
 foreach($n in @('Standalone','Integrated','Install-ORION.ps1','Launch-ORION.ps1','Verify-ORION.ps1','Uninstall-ORION.ps1','WINDOWS-QUICKSTART.md','ACCEPTANCE-TESTS.md','OPERATING-MANUAL.md','RELEASE-GATES.md','RC-AUDIT.md','RC-ACCEPTANCE.md','SHA256.json','build.json')){
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot $n) -Destination $stage -Recurse
 }
 & (Join-Path $stage 'Verify-ORION.ps1') -Root $stage
 Move-Item -LiteralPath $stage -Destination $dest
}catch{if(Test-Path -LiteralPath $stage){Remove-Item -LiteralPath $stage -Recurse -Force};throw}
if(-not $NoShortcut){
 $folder=[Environment]::GetFolderPath('Programs')
 $link=Join-Path $folder ("ORION Studio "+$build.commit.Substring(0,12)+".lnk")
 $shell=New-Object -ComObject WScript.Shell
 $shortcut=$shell.CreateShortcut($link)
 $shortcut.TargetPath=Join-Path $dest "$Mode\ORION.exe"
 $shortcut.WorkingDirectory=Join-Path $dest $Mode
 $shortcut.Save()
}
Write-Host "Installed at $dest. Projects and recordings are not moved. No administrator rights required."
