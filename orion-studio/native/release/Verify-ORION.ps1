param([string]$Root=$PSScriptRoot)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath $Root).Path.TrimEnd('\')
$m=Get-Content -LiteralPath (Join-Path $Root 'SHA256.json') -Raw | ConvertFrom-Json
if($m.schema -ne 1 -or @($m.files).Count -ne 13){throw 'Invalid package manifest'}
$expected=@('Standalone/ORION.exe','Integrated/ORION.exe','Install-ORION.ps1','Launch-ORION.ps1','Verify-ORION.ps1','Uninstall-ORION.ps1','WINDOWS-QUICKSTART.md','ACCEPTANCE-TESTS.md','OPERATING-MANUAL.md','RELEASE-GATES.md','RC-AUDIT.md','RC-ACCEPTANCE.md','build.json')
$seen=@{}
foreach($f in $m.files){
 if($expected -cnotcontains $f.path -or $seen.ContainsKey($f.path) -or $f.sha256 -cnotmatch '^[a-f0-9]{64}$'){throw 'Unexpected manifest entry'}
 $seen[$f.path]=$true
 $p=Join-Path $Root $f.path
 $item=Get-Item -LiteralPath $p
 if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.Length -ne $f.bytes -or (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash.ToLowerInvariant() -cne $f.sha256){throw "Verification failed: $($f.path)"}
}
Write-Host 'Package files verified (SHA-256). This is integrity checking, not publisher authentication.'
