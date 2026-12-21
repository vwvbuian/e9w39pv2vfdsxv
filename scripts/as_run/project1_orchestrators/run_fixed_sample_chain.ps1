$ErrorActionPreference = "Continue"
$LOGDIR = "D:\project\Fd\Project1\logs"
$ALPHA  = "D:\project\CudaRuntime1\pyro_compare\alpha"
$SCALE  = "D:\project\CudaRuntime1\pyro_compare\scaling"
$EXE    = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD     = "D:\project\Fd\Project1\x64\Release"
$LOG    = Join-Path $LOGDIR "fixed_sample.log"
$CSV    = "$SCALE\tpcds3_fixed_sample_1413.csv"
$GT     = 258806
$samples = @("2000000","4000000","8000000","100000")

# 1) 等待 alpha 实验(ours repeat + pyro)全部完成
Add-Content $LOG "== fixed-sample chain start, waiting alpha experiments $(Get-Date -Format 'HH:mm:ss') =="
$deadline = (Get-Date).AddHours(6)
while ((Get-Date) -lt $deadline) {
  $o = $false; $p = $false
  if (Test-Path "$LOGDIR\alpha_repeat.log") { if (Select-String -Path "$LOGDIR\alpha_repeat.log" -Pattern 'ALL DONE' -Quiet -ErrorAction SilentlyContinue) { $o = $true } }
  if (Test-Path "$LOGDIR\alpha_pyro.log")   { if (Select-String -Path "$LOGDIR\alpha_pyro.log" -Pattern 'ALL DONE' -Quiet -ErrorAction SilentlyContinue)   { $p = $true } }
  if ($o -and $p) { break }
  Start-Sleep -Seconds 30
}
Add-Content $LOG "== alpha experiments DONE, enabling fixed-sample $(Get-Date -Format 'HH:mm:ss') =="

# 2) enable + rebuild
& wsl.exe -e bash -c "bash /mnt/d/project/Fd/Project1/logs/enable_fixed_sample.sh" | Out-Null
cmd.exe /c "D:\project\Fd\Project1\build_test.bat" > "$LOGDIR\build_fixed.log" 2>&1
Add-Content $LOG "== rebuilt with FIXED_SAMPLE enabled =="

# 3) run 4 sample sizes (14/13, alpha=0.01)
"n_pairs,agr_size,sample_size,sampler_s,auditor_s,total_s,wall,whole,incomplete" | Out-File -Encoding ascii $CSV
foreach ($n in $samples) {
  $STATS = "$ALPHA\ss_join_i_hd_cd_t_d_stati0.01_default.txt"
  $JSON  = "$ALPHA\ss_join_i_hd_cd_t_d_ours0.01_default.json"
  $out = Join-Path $LOGDIR "fs_$n.stdout.log"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
  $t0 = Get-Date
  Start-Process -FilePath $EXE -ArgumentList "ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode $n 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
  $ok = $false; $dl = (Get-Date).AddSeconds(3600)
  while ((Get-Date) -lt $dl) {
    if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
    Start-Sleep -Milliseconds 300
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  if ($ok) {
    $b = Get-Content -Raw $STATS
    $agr  = if ($b -match 'agr_size:(\d+)') { $matches[1] } else { "?" }
    $ss   = if ($b -match 'sample_size:(\d+)') { $matches[1] } else { "?" }
    $sm   = if ($b -match 'sampler::([0-9.]+)') { $matches[1] } else { "?" }
    $au   = if ($b -match 'auditor::([0-9.]+)') { $matches[1] } else { "?" }
    $tt   = if ($b -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    $wh   = if ($b -match 'whole:(\d+)') { $matches[1] } else { "?" }
    $end = (Get-Item $STATS).LastWriteTime; $st = (Get-Item $out).CreationTime
    $wall = [math]::Round(($end - $st).TotalSeconds, 1)
    $inc  = if ($wh -match '^\d+$') { $GT - [int]$wh } else { "?" }
    Add-Content $CSV "$n,$agr,$ss,$sm,$au,$tt,$wall,$wh,$inc"
    Add-Content $LOG "== n=$n DONE wall=${wall}s agr=$agr sample=$ss sm=$sm au=$au total=$tt whole=$wh inc=$inc =="
  } else {
    Add-Content $CSV "$n,?,?,?,?,?,TIMEOUT,?,?"
    Add-Content $LOG "== n=$n TIMEOUT =="
  }
}

# 4) revert + rebuild (恢复自适应)
& wsl.exe -e bash -c "bash /mnt/d/project/Fd/Project1/logs/disable_fixed_sample.sh" | Out-Null
cmd.exe /c "D:\project\Fd\Project1\build_test.bat" > "$LOGDIR\build_revert2.log" 2>&1
Add-Content $LOG "== fixed-sample ALL DONE, adaptive sampling restored $(Get-Date -Format 'HH:mm:ss') =="
