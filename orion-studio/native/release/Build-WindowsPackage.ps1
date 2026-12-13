param(
 [Parameter(Mandatory=$true)][string]$Standalone,
 [Parameter(Mandatory=$true)][string]$Integrated,
 [Parameter(Mandatory=$true)][string]$Output,
 [Parameter(Mandatory=$true)][ValidatePattern('^[0-9a-f]{40}$')][string]$Commit
)
$ErrorActionPreference='Stop'
$here=$PSScriptRoot
function OneExe($root) {
 $files=@(Get-ChildItem -LiteralPath $root -Filter '*.exe' -File -Recurse)
 if($files.Count -ne 1){throw "Expected exactly one executable in $root"}
 return $files[0].FullName
}
if(Test-Path -LiteralPath $Output){throw 'Output already exists'}
New-Item -ItemType Directory -Path $Output | Out-Null
$Output=(Resolve-Path -LiteralPath $Output).Path
$root=Join-Path $Output 'ORION-Windows'
New-Item -ItemType Directory -Path $root | Out-Null
foreach($mode in @('Standalone','Integrated')){
 $dir=Join-Path $root $mode
 New-Item -ItemType Directory -Path $dir | Out-Null
 $src=if($mode -eq 'Standalone'){OneExe $Standalone}else{OneExe $Integrated}
 Copy-Item -LiteralPath $src -Destination (Join-Path $dir 'ORION.exe')
}
foreach($name in @('Install-ORION.ps1','Launch-ORION.ps1','Verify-ORION.ps1','Uninstall-ORION.ps1','WINDOWS-QUICKSTART.md','ACCEPTANCE-TESTS.md','OPERATING-MANUAL.md','RELEASE-GATES.md')){
 Copy-Item -LiteralPath (Join-Path $here $name) -Destination $root
}
@{ product='ORION Studio'; version='1.0-preview'; commit=$Commit; platform='Windows x64'; packagedUtc=[DateTime]::UtcNow.ToString('o') } | ConvertTo-Json | Set-Content -Encoding UTF8 (Join-Path $root 'build.json')
$files=@(Get-ChildItem -LiteralPath $root -File -Recurse | Sort-Object FullName | ForEach-Object {
 @{ path=$_.FullName.Substring($root.Length+1).Replace('\','/'); bytes=$_.Length; sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant() }
})
@{schema=1; files=$files} | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $root 'SHA256.json')
& (Join-Path $root 'Verify-ORION.ps1') -Root $root
$zip=Join-Path $Output ("ORION-Windows-preview-"+$Commit.Substring(0,12)+".zip")
Compress-Archive -LiteralPath $root -DestinationPath $zip -CompressionLevel Optimal
$test=Join-Path $Output 'verification'
Expand-Archive -LiteralPath $zip -DestinationPath $test
& (Join-Path $test 'ORION-Windows\Verify-ORION.ps1') -Root (Join-Path $test 'ORION-Windows')
Remove-Item -LiteralPath $test -Recurse -Force
Remove-Item -LiteralPath $root -Recurse -Force
(Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()+"  "+(Split-Path $zip -Leaf) | Set-Content -Encoding ascii ($zip+'.sha256')
