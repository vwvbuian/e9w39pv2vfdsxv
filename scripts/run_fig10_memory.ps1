# Fig. 10: peak WorkingSet64 of Hyper-AFD (Windows), polled every 200 ms.
# Usage (from repository root): powershell -File scripts/run_fig10_memory.ps1
$ROOT = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$EXE  = Join-Path $ROOT "hyperafd.exe"
$OUT  = Join-Path $ROOT "results\run_output\fig10_memory_ours.csv"
New-Item -ItemType Directory -Force (Split-Path $OUT) | Out-Null
"dataset,wall_s,peak_rss_mb,minimal_afd" | Out-File -Encoding ascii $OUT
$datasets = @("diabetic_30c","DITAG_FEATURE","tpcds_1","store_sales")
foreach ($ds in $datasets) {
  $cfg = Join-Path $ROOT "configs\$ds.json"
  $tmpCfg = Join-Path $ROOT "results\run_output\configs\${ds}_mem.json"
  New-Item -ItemType Directory -Force (Split-Path $tmpCfg) | Out-Null
  $j = Get-Content -Raw $cfg | ConvertFrom-Json
  $j | Add-Member -NotePropertyName SEED -NotePropertyValue "42" -Force
  $j | ConvertTo-Json -Depth 10 | Out-File -Encoding utf8 $tmpCfg
  $log = Join-Path $ROOT "results\run_output\${ds}_mem_stdout.log"
  $t0 = Get-Date; $peak = 0
  Start-Process -FilePath $EXE -ArgumentList "-f",$tmpCfg -WorkingDirectory $ROOT -RedirectStandardOutput $log | Out-Null
  while ($true) {
    $ps = @(Get-Process -Name hyperafd -ErrorAction SilentlyContinue)
    if ($ps.Count -gt 0) {
      $m = ($ps | Measure-Object -Property WorkingSet64 -Maximum).Maximum
      if ($m -gt $peak) { $peak = $m }
    }
    $stati = Get-ChildItem (Join-Path $ROOT "${ds}_stati_*.txt") -ErrorAction SilentlyContinue
    if ($stati -and (Select-String -Path $stati.FullName -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue)) { break }
    if (-not $ps -and $stati) { break }
    Start-Sleep -Milliseconds 200
  }
  Get-Process -Name hyperafd -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  $wall = [math]::Round(((Get-Date)-$t0).TotalSeconds,1)
  $peakMb = [math]::Round($peak/1MB,0)
  Add-Content $OUT "$ds,$wall,$peakMb,"
}
Write-Host "wrote $OUT"
