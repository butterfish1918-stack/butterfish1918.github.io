param([Parameter(Mandatory=$true)][string]$PackageDirectory,[Parameter(Mandatory=$true)][ValidatePattern('^[0-9a-f]{40}$')][string]$Commit)
$ErrorActionPreference='Stop'
$version=(Get-Content -LiteralPath (Join-Path $PSScriptRoot 'VERSION') -Raw).Trim()
$package=(Resolve-Path -LiteralPath $PackageDirectory).Path
$zip=@(Get-ChildItem -LiteralPath $package -File -Filter '*.zip')
if($zip.Count -ne 1){throw 'Expected one portable package'}
$tmp=Join-Path ([IO.Path]::GetTempPath()) ('ORION-setup-'+[Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tmp | Out-Null
try{
 Expand-Archive -LiteralPath $zip[0].FullName -DestinationPath $tmp
 $payload=Join-Path $tmp 'ORION-Windows'
 & (Join-Path $payload 'Verify-ORION.ps1') -Root $payload
 $build=Get-Content -LiteralPath (Join-Path $payload 'build.json') -Raw | ConvertFrom-Json
 if($build.commit -cne $Commit -or $build.version -cne $version){throw 'Payload version mismatch'}
 $iscc=Join-Path ( [Environment]::GetFolderPath('ProgramFilesX86')) 'Inno Setup 6\ISCC.exe'
 if(!(Test-Path -LiteralPath $iscc)){throw 'Inno Setup compiler missing'}
 & $iscc "/DPayload=$payload" "/DOutput=$package" "/DReleaseVersion=$version" (Join-Path $PSScriptRoot 'ORION.iss')
 if($LASTEXITCODE -ne 0){throw 'Inno Setup compile failed'}
 $exe=Join-Path $package "ORION-Studio-$version-Windows-x64-Setup.exe"
 if(!(Test-Path -LiteralPath $exe)){throw 'Setup executable missing'}
 $dest=Join-Path $tmp 'Installed'
 $data=Join-Path $tmp 'Project'
 New-Item -ItemType Directory -Path $data | Out-Null
 $sentinel=Join-Path $data 'original.wav'
 'preserve project' | Set-Content -LiteralPath $sentinel
 $before=(Get-FileHash -LiteralPath $sentinel).Hash
 $arguments=@('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/NOCLOSEAPPLICATIONS','/NOICONS',('/DIR="'+$dest+'"'),('/LOG="'+(Join-Path $tmp 'install.log')+'"'))
 $proc=Start-Process -FilePath $exe -ArgumentList $arguments -Wait -PassThru
 if($proc.ExitCode -ne 0){throw "Setup failed: $($proc.ExitCode)"}
 foreach($mode in @('Integrated','Standalone')){
  if((Get-FileHash -LiteralPath (Join-Path $dest "$mode\ORION.exe")).Hash -cne (Get-FileHash -LiteralPath (Join-Path $payload "$mode\ORION.exe")).Hash){throw 'Installed executable differs'}
 }
 $unknown=Join-Path $dest 'Keep-me.txt';'unmanaged' | Set-Content -LiteralPath $unknown
 # Exercise the same AppId and overwrite policy with an in-place reinstall.
 $proc=Start-Process -FilePath $exe -ArgumentList $arguments -Wait -PassThru
 if($proc.ExitCode -ne 0 -or !(Test-Path -LiteralPath $unknown)){throw 'In-place reinstall failed'}
 $uninstaller=Join-Path $dest 'unins000.exe'
 $proc=Start-Process -FilePath $uninstaller -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART') -Wait -PassThru
 if($proc.ExitCode -ne 0 -or (Test-Path -LiteralPath (Join-Path $dest 'Integrated\ORION.exe')) -or !(Test-Path -LiteralPath $unknown) -or (Get-FileHash -LiteralPath $sentinel).Hash -cne $before){throw 'Removal or preservation test failed'}
 $hash=(Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash.ToLowerInvariant()
 "$hash  $(Split-Path $exe -Leaf)" | Set-Content -Encoding ascii ($exe+'.sha256')
 @("PASS: $Commit","Version: $version","Setup SHA-256: $hash","Silent setup, installed executable checks, same-version in-place reinstall and uninstall preserving unmanaged files passed.","GUI wizard, previous-version upgrade, actual audio and plugins not tested.") | Set-Content -Encoding UTF8 (Join-Path $package 'SETUP-TEST-RESULT.txt')
}finally{Remove-Item -LiteralPath $tmp -Recurse -Force}
