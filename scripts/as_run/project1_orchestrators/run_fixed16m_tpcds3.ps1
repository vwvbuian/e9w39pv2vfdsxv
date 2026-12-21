$ErrorActionPreference = "Continue"
$ALPHA  = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE    = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD     = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG    = Join-Path $LOGDIR "fixed16m_tpcds3.log"
$CSV    = "$ALPHA\fixed16m_tpcds3_results.csv"

$n    = "16000000"
$name = "ss_join_i_hd_cd_t_d"
$inp  = "ss_join_i_hd_cd_t_d_encode"
$gt   = 258806
$MEMCAP_GB = 60   # Project1 内存保护上限(GB)，超过即 kill，保护并发中的 pyro

"dataset,n_pairs,agr_size,sample_size,sampler_s,auditor_s,total_s,wall,whole,incomplete" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== tpcds3 16M start (memcap=${MEMCAP_GB}GB) $(Get-Date -Format 'HH:mm:ss') =="

$STATS = "$ALPHA\${name}_stati0.01_default.txt"
$JSON  = "$ALPHA\${name}_ours0.01_default.json"
$out   = Join-Path $LOGDIR "f16m_${name}.stdout.log"

Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue

Start-Process -FilePath $EXE -ArgumentList "$name $inp $n 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null

$ok=$false; $oom=$false; $dl=(Get-Date).AddSeconds(7200)
while ((Get-Date) -lt $dl) {
  if (Test-Path $STATS) {
    if (Select-String -Path $STATS -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok=$true; break }
  }
  $p = Get-Process -Name Project1 -ErrorAction SilentlyContinue
  if ($p) {
    $gb = ($p | Measure-Object -Property WorkingSet64 -Sum).Sum / 1GB
    if ($gb -gt $MEMCAP_GB) { $oom=$true; break }
  }
  Start-Sleep -Milliseconds 500
}
Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue

if ($ok) {
  $b = Get-Content -Raw $STATS
  $agr = if ($b -match 'agr_size:(\d+)')    { $matches[1] } else { "?" }
  $ss  = if ($b -match 'sample_size:(\d+)') { $matches[1] } else { "?" }
  $sm  = if ($b -match 'sampler::([0-9.]+)') { $matches[1] } else { "?" }
  $au  = if ($b -match 'auditor::([0-9.]+)') { $matches[1] } else { "?" }
  $tt  = if ($b -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
  $wh  = if ($b -match 'whole:(\d+)')     { $matches[1] } else { "?" }
  $end = (Get-Item $STATS).LastWriteTime; $st = (Get-Item $out).CreationTime
  $wall = [math]::Round(($end - $st).TotalSeconds, 1)
  $inc  = if ($wh -match '^\d+$') { $gt - [int]$wh } else { "?" }
  Add-Content $CSV "$name,$n,$agr,$ss,$sm,$au,$tt,$wall,$wh,$inc"
  Add-Content $LOG "== $name n=$n DONE wall=${wall}s agr=$agr sample=$ss sm=$sm au=$au total=$tt whole=$wh inc=$inc =="
} elseif ($oom) {
  Add-Content $LOG "== $name n=$n OOM_KILLED (Project1 mem > ${MEMCAP_GB}GB) =="
  Add-Content $CSV "$name,$n,?,?,?,?,?,OOM_KILLED,?,?"
} else {
  Add-Content $LOG "== $name n=$n TIMEOUT =="
  Add-Content $CSV "$name,$n,?,?,?,?,?,TIMEOUT,?,?"
}
Add-Content $LOG "== tpcds3 16M END $(Get-Date -Format 'HH:mm:ss') =="
