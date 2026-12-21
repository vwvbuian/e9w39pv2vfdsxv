$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOG   = "$PSScriptRoot\mem_peak_ours_fix.log"
$CSV   = "$SCALE\mem_peak_ours_results.csv"

$runs = @(
  @{n="diabetic_30c";  i="diabetic_30c_encode"},
  @{n="atom";          i="atom_encode"},
  @{n="inv_join_w_i_d";i="inv_join_w_i_d_encode"},
  @{n="store_sales";   i="store_sales_encode"}
)

"dataset,wall,peak_rss_mb,afd" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== mem peak ours FIX start $(Get-Date -Format 'HH:mm:ss') =="

foreach ($r in $runs) {
  $name = $r.n; $inp = $r.i
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $out   = "$PSScriptRoot\memfix_${name}.stdout.log"
  # 彻底清理 + 等待旧进程完全退出
  taskkill /F /IM Project1.exe 2>$null | Out-Null
  Start-Sleep -Seconds 3
  Remove-Item -Force $STATS,$out -ErrorAction SilentlyContinue
  $t0 = Get-Date
  Start-Process -FilePath $EXE -ArgumentList "$name $inp 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out | Out-Null

  $ok=$false; $peak=0; $peak_cnt=0
  $deadline = (Get-Date).AddSeconds(3600)
  while ((Get-Date) -lt $deadline) {
    $ps = @(Get-Process -Name Project1 -ErrorAction SilentlyContinue)
    if ($ps.Count -gt 0) {
      # 只取单个进程的最大 WorkingSet64（不累加，避免残留进程污染）
      $m = ($ps | Measure-Object -Property WorkingSet64 -Maximum).Maximum
      if ($m -gt $peak) { $peak = $m; $peak_cnt = $ps.Count }
    }
    if (Test-Path $STATS) {
      if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok=$true; break }
    }
    Start-Sleep -Milliseconds 200
  }
  taskkill /F /IM Project1.exe 2>$null | Out-Null
  Start-Sleep -Seconds 2
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  $peak_mb = [math]::Round($peak / 1MB, 0)
  if ($ok) {
    $body = Get-Content -Raw $STATS
    $lba = if ($body -match 'lower_bound_afd:(\d+)') { $matches[1] } else { "?" }
    Add-Content $CSV "$name,$wall,$peak_mb,$lba"
    Add-Content $LOG "== $name DONE wall=${wall}s peak=${peak_mb}MB (procs=$peak_cnt) lba=$lba =="
  } else {
    Add-Content $CSV "$name,TIMEOUT,$peak_mb,?"
    Add-Content $LOG "== $name TIMEOUT wall=${wall}s peak=${peak_mb}MB =="
  }
}
Add-Content $LOG "== mem peak ours FIX ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
