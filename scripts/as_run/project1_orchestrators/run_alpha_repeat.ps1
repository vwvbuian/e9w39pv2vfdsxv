$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "alpha_repeat.log"
$CSV   = "$ALPHA\diabetic_30c_alpha_1413_repeat.csv"
$REPEATS = 4
$runs = @(
  @{a="0.001"; df="d30c_a001"; gt=93021}, @{a="0.005"; df="d30c_a005"; gt=37150},
  @{a="0.01";  df="d30c_a01";  gt=23453}, @{a="0.02";  df="d30c_a02";  gt=13969},
  @{a="0.03";  df="d30c_a03";  gt=10604}, @{a="0.05";  df="d30c_a05";  gt=6886},
  @{a="0.1";   df="d30c_a1";   gt=3749},  @{a="0.2";   df="d30c_a2";   gt=1696}
)
"alpha,repeat,wall,total_time,validated,candidates,lower_bound_afd,whole,incomplete" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== alpha-repeat start (each alpha x$REPEATS extra) $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($r in $runs) {
  $a = $r.a; $df = $r.df; $gt = $r.gt
  for ($rep=1; $rep -le $REPEATS; $rep++) {
    $STATS = "$ALPHA\${df}_stati${a}_default.txt"
    $JSON  = "$ALPHA\${df}_ours${a}_default.json"
    $out = Join-Path $LOGDIR "rep_${a}_r$rep.stdout.log"
    Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
    Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
    $t0 = Get-Date
    Start-Process -FilePath $EXE -ArgumentList "$df diabetic_30c_encode 0 $a 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
    $ok = $false; $deadline = (Get-Date).AddSeconds(1800)
    while ((Get-Date) -lt $deadline) {
      # 等 whole: 确保 GT 比对完成(上次等 total_time 导致 whole 丢失)
      if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
      Start-Sleep -Milliseconds 300
    }
    Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
    if ($ok) {
      $body = Get-Content -Raw $STATS
      $tt   = if ($body -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
      $val  = if ($body -match 'to_calculate:(\d+)') { $matches[1] } else { "?" }
      $cand = if ($body -match 'candidates:(\d+)') { $matches[1] } else { "?" }
      $lba  = if ($body -match 'lower_bound_afd:(\d+)') { $matches[1] } else { "?" }
      $whole= if ($body -match 'whole:(\d+)') { $matches[1] } else { "?" }
      $end  = (Get-Item $STATS).LastWriteTime; $start = (Get-Item $out).CreationTime
      $wall = [math]::Round(($end - $start).TotalSeconds, 2)
      $inc  = if ($whole -match '^\d+$') { $gt - [int]$whole } else { "?" }
      Add-Content $CSV "$a,$rep,$wall,$tt,$val,$cand,$lba,$whole,$inc"
      Add-Content $LOG "== alpha=$a r$rep DONE wall=${wall}s inc=$inc whole=$whole =="
    } else {
      Add-Content $CSV "$a,$rep,TIMEOUT,?,?,?,?,?,?"
      Add-Content $LOG "== alpha=$a r$rep TIMEOUT =="
    }
  }
}
Add-Content $LOG "== alpha-repeat ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
