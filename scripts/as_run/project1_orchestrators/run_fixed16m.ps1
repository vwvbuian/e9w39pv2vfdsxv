$ErrorActionPreference = "Continue"
$ALPHA  = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE    = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD     = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG    = Join-Path $LOGDIR "fixed16m.log"
$CSV    = "$ALPHA\fixed16m_results.csv"
$n = "16000000"   # 16M sampling

$dsets = @(
  @{name="inv_join_w_i_d"; inp="inv_join_w_i_d_encode"; gt=30582},
  @{name="cc_join_ss";     inp="cc_join_ss";           gt=28359}
)

"dataset,n_pairs,agr_size,sample_size,sampler_s,auditor_s,total_s,wall,whole,incomplete" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== fixed16m (inv_join + cc_join, 16M, 14/13) start $(Get-Date -Format 'HH:mm:ss') =="

foreach ($d in $dsets) {
  $name  = $d.name
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $JSON  = "$ALPHA\${name}_ours0.01_default.json"
  $out   = Join-Path $LOGDIR "f16m_${name}.stdout.log"

  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue

  Add-Content $LOG "== $name n=$n start $(Get-Date -Format 'HH:mm:ss') =="
  Start-Process -FilePath $EXE -ArgumentList "$name $($d.inp) $n 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null

  $ok = $false; $dl = (Get-Date).AddSeconds(7200)
  while ((Get-Date) -lt $dl) {
    if (Test-Path $STATS) {
      if (Select-String -Path $STATS -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break }
    }
    Start-Sleep -Milliseconds 300
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue

  if ($ok) {
    $b = Get-Content -Raw $STATS
    $agr = if ($b -match 'agr_size:(\d+)')  { $matches[1] } else { "?" }
    $ss  = if ($b -match 'sample_size:(\d+)') { $matches[1] } else { "?" }
    $sm  = if ($b -match 'sampler::([0-9.]+)') { $matches[1] } else { "?" }
    $au  = if ($b -match 'auditor::([0-9.]+)') { $matches[1] } else { "?" }
    $tt  = if ($b -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    $wh  = if ($b -match 'whole:(\d+)')   { $matches[1] } else { "?" }
    $end = (Get-Item $STATS).LastWriteTime; $st = (Get-Item $out).CreationTime
    $wall = [math]::Round(($end - $st).TotalSeconds, 1)
    $inc  = if ($wh -match '^\d+$') { $d.gt - [int]$wh } else { "?" }
    Add-Content $CSV "$name,$n,$agr,$ss,$sm,$au,$tt,$wall,$wh,$inc"
    Add-Content $LOG "== $name n=$n DONE wall=${wall}s agr=$agr sample=$ss sm=$sm au=$au total=$tt whole=$wh inc=$inc =="
  } else {
    Add-Content $CSV "$name,$n,?,?,?,?,?,TIMEOUT,?,?"
    Add-Content $LOG "== $name n=$n TIMEOUT =="
  }
}

Add-Content $LOG "== fixed16m ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
