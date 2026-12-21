$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$out   = "$PSScriptRoot\memfix_ditag_feature.stdout.log"
$STATS = "$ALPHA\ditag_feature_stati0.01_default.txt"
taskkill /F /IM Project1.exe 2>$null | Out-Null
Start-Sleep -Seconds 3
Remove-Item -Force $out,$STATS -ErrorAction SilentlyContinue
$t0 = Get-Date
Start-Process -FilePath $EXE -ArgumentList "ditag_feature ditag_feature_encode 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out | Out-Null
$ok=$false; $peak=0
$deadline = (Get-Date).AddSeconds(600)
while ((Get-Date) -lt $deadline) {
  $ps = @(Get-Process -Name Project1 -ErrorAction SilentlyContinue)
  if ($ps.Count -gt 0) {
    $m = ($ps | Measure-Object -Property WorkingSet64 -Maximum).Maximum
    if ($m -gt $peak) { $peak = $m }
  }
  if (Test-Path $STATS) {
    if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok=$true; break }
  }
  Start-Sleep -Milliseconds 200
}
taskkill /F /IM Project1.exe 2>$null | Out-Null
$wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
$peak_mb = [math]::Round($peak / 1MB, 0)
$lba = "?"
if ($ok -and (Test-Path $STATS)) {
  $body = Get-Content -Raw $STATS
  if ($body -match 'lower_bound_afd:(\d+)') { $lba = $matches[1] }
}
Write-Output "ditag_feature ours: wall=${wall}s peak=${peak_mb}MB lba=$lba"
