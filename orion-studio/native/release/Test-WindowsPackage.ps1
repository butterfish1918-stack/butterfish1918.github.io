param([Parameter(Mandatory=$true)][string]$PackageDirectory,[Parameter(Mandatory=$true)][ValidatePattern('^[a-f0-9]{40}$')][string]$Commit)
$ErrorActionPreference='Stop'
$version=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'VERSION') -Raw).Trim()
$package=(Resolve-Path -LiteralPath $PackageDirectory).Path
$zip=@(Get-ChildItem -LiteralPath $package -File -Filter '*.zip')
if($zip.Count -ne 1){throw 'Expected one candidate ZIP'}
$hash=(Get-Content -LiteralPath ($zip[0].FullName+'.sha256') -Raw).Trim().Split(' ')[0]
if((Get-FileHash -LiteralPath $zip[0].FullName -Algorithm SHA256).Hash.ToLowerInvariant() -cne $hash){throw 'ZIP hash mismatch'}
$test=Join-Path ([IO.Path]::GetTempPath()) ('orion-package-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $test | Out-Null
$original=$env:LOCALAPPDATA
try{
 Expand-Archive -LiteralPath $zip[0].FullName -DestinationPath $test
 $root=Join-Path $test 'ORION-Windows'
 & (Join-Path $root 'Verify-ORION.ps1') -Root $root
 $metadata=Get-Content -LiteralPath (Join-Path $root 'build.json') -Raw | ConvertFrom-Json
 if($metadata.commit -cne $Commit -or $metadata.version -cne $version -or $metadata.finalRelease -ne $false){throw 'Wrong release identity'}
 $env:LOCALAPPDATA=Join-Path $test 'LocalAppData'
 $studio=Join-Path $env:LOCALAPPDATA 'ORION Studio'
 $project=Join-Path $studio 'DisposableProject'
 New-Item -ItemType Directory -Path $project -Force | Out-Null
 $sentinel=Join-Path $project 'original.wav'
 'sentinel: do not modify' | Set-Content -LiteralPath $sentinel
 $before=(Get-FileHash -LiteralPath $sentinel).Hash
 & (Join-Path $root 'Install-ORION.ps1') -NoShortcut
 $installed=Join-Path $studio ('Releases\'+$Commit)
 & (Join-Path $installed 'Verify-ORION.ps1') -Root $installed
 & (Join-Path $installed 'Launch-ORION.ps1') -Mode Standalone -DiagnosticsOnly
 $diagnostics=Join-Path $studio 'Diagnostics'
 if(@(Get-ChildItem -LiteralPath $diagnostics -Filter 'launch-*.txt').Count -ne 1){throw 'Launch diagnostics missing'}
 # Corrupt an installed disposable copy; verification must reject it.
 $manual=Join-Path $installed 'OPERATING-MANUAL.md'
 'tampered' | Add-Content -LiteralPath $manual
 $rejected=$false
 try{& (Join-Path $installed 'Verify-ORION.ps1') -Root $installed}catch{$rejected=$true}
 if(-not $rejected){throw 'Tampered package accepted'}
 Copy-Item -LiteralPath (Join-Path $root 'OPERATING-MANUAL.md') -Destination $manual -Force
 & (Join-Path $installed 'Verify-ORION.ps1') -Root $installed
 $unknown=Join-Path $installed 'Keep-me.txt'
 'unmanaged file' | Set-Content -LiteralPath $unknown
 & (Join-Path $installed 'Uninstall-ORION.ps1') -ConfirmRemoval
 if((Test-Path -LiteralPath (Join-Path $installed 'Integrated\ORION.exe')) -or (Test-Path -LiteralPath (Join-Path $installed 'Standalone\ORION.exe'))){throw 'Uninstall did not remove binaries'}
 if(!(Test-Path -LiteralPath $unknown) -or (Get-FileHash -LiteralPath $sentinel).Hash -cne $before -or !(Test-Path -LiteralPath $diagnostics)){throw 'Uninstall altered unmanaged files'}
 @("PASS: $Commit","ZIP SHA-256: $hash","Package verification, isolated no-shortcut installation, diagnostics-only invocation, tamper rejection, removal and unmanaged file preservation passed.","GUI launch, shortcuts, physical audio and plugins were not exercised.") | Set-Content -Encoding UTF8 (Join-Path $package 'PACKAGE-SMOKE-RESULT.txt')
}finally{
 $env:LOCALAPPDATA=$original
 Remove-Item -LiteralPath $test -Recurse -Force
}
