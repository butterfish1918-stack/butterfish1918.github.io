param([ValidateSet('Integrated','Standalone')][string]$Mode='Integrated',[switch]$DiagnosticsOnly)
$ErrorActionPreference='Stop'
& (Join-Path $PSScriptRoot 'Verify-ORION.ps1')
$exe=Join-Path $PSScriptRoot "$Mode\ORION.exe"
$logdir=Join-Path $env:LOCALAPPDATA 'ORION Studio\Diagnostics'
New-Item -ItemType Directory -Path $logdir -Force | Out-Null
$log=Join-Path $logdir ("launch-"+[DateTime]::UtcNow.ToString('yyyyMMdd-HHmmss-fff')+'.txt')
$web=@()
foreach($p in @("HKLM:\SOFTWARE\WOW6432Node\Microsoft\EdgeUpdate\Clients","HKLM:\SOFTWARE\Microsoft\EdgeUpdate\Clients","HKCU:\SOFTWARE\Microsoft\EdgeUpdate\Clients")){
 if(Test-Path $p){$web+=@(Get-ChildItem $p -ErrorAction SilentlyContinue | ForEach-Object {Get-ItemProperty $_.PSPath -ErrorAction SilentlyContinue} | Where-Object {$_.name -match 'WebView2'})}
}
@("UTC: $([DateTime]::UtcNow.ToString('o'))","OS: $([Environment]::OSVersion.VersionString)","64-bit OS: $([Environment]::Is64BitOperatingSystem)","Mode: $Mode","WebView2 registry entries: $($web.Count)","Executable SHA256: $((Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash)") | Set-Content -Encoding UTF8 $log
if($Mode -eq 'Integrated' -and $web.Count -eq 0){Write-Warning 'WebView2 was not detected in the usual registry locations. Install the Microsoft Evergreen runtime if integrated composition fails, or use Standalone.'}
if(-not $DiagnosticsOnly){
 try{$p=Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru -Wait; "Process exit code: $($p.ExitCode)" | Add-Content $log; if($p.ExitCode -ne 0){Write-Warning "ORION exited with code $($p.ExitCode)"}}
 catch{"Launch failed: $($_.Exception.Message)" | Add-Content $log;throw}
}
Write-Host "Diagnostics: $log"
