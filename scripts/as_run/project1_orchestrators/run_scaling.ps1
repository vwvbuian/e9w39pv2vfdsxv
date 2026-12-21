$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$RUNLOG = Join-Path $LOGDIR "scaling_run.log"
$CSV    = Join-Path $SCALE "results_scaling.csv"
New-Item -ItemType Directory -Force -Path "$SCALE\col","$SCALE\row" | Out-Null
if (-not (Test-Path $CSV)) { Add-Content $CSV "axis,name,cols,rows,lower_bound_afd,candidates,total_time,wall" }
Add-Content $RUNLOG "== scaling batch start $(Get-Date -Format 'MM-dd HH:mm:ss') =="
function Run-One($axis, $name) {
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $JSON  = "$ALPHA\${name}_ours0.01_default.json"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON -ErrorAction SilentlyContinue
  $out = Join-Path $LOGDIR "scale_$name.stdout.log"; $err = Join-Path $LOGDIR "scale_$name.stderr.log"
  Remove-Item -Force $out,$err -ErrorAction SilentlyContinue
  $t0 = Get-Date
  Start-Process -FilePath $EXE -ArgumentList "$name $name 0 0.01 14 14" -WorkingDirectory $WD -RedirectStandardOutput $out -RedirectStandardError $err | Out-Null
  $ok = $false
  $deadline = (Get-Date).AddSeconds(3900)
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $STATS) {
      if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break }
    }
    Start-Sleep -Seconds 5
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
  if ($ok) {
    $body = Get-Content -Raw $STATS
    $cols = if ($body -match 'column_size:(\d+)') { $matches[1] } else { "?" }
    $rows = if ($body -match 'rec_size:(\d+)') { $matches[1] } else { "?" }
    $lba  = if ($body -match 'lower_bound_afd:(\d+)') { $matches[1] } else { "?" }
    $cand = if ($body -match 'candidates:(\d+)') { $matches[1] } else { "?" }
    $tt   = if ($body -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    Copy-Item -Force $STATS "$SCALE\$axis\$name.txt"
    Copy-Item -Force $JSON  "$SCALE\$axis\$name.json"
    Add-Content $CSV "$axis,$name,$cols,$rows,$lba,$cand,$tt,$wall"
    Add-Content $RUNLOG "== $axis $name DONE wall=${wall}s cols=$cols rows=$rows lba=$lba cand=$cand total=$tt $(Get-Date -Format 'HH:mm:ss') =="
  } else {
    Add-Content $CSV "$axis,$name,?,?,?,?,?,TIMEOUT_$wall"
    Add-Content $RUNLOG "== $axis $name TIMEOUT wall=${wall}s =="
  }
}
foreach ($c in 20,25,30,35,40,45,50,55,60,65) { Run-One "col" "nc_$c" }
foreach ($c in 20,25,30,35,40,45,50,55,60,65,70,75,80,85,90,95,100) { Run-One "col" "col_$c" }
foreach ($r in 100000,200000,300000,400000,500000,600000,700000,800000,900000,1000000) { Run-One "row" "nc_col_50_row$r" }
foreach ($r in 100000,200000,300000,400000,500000,600000,700000,800000,900000,1000000) { Run-One "row" "ss_col80row_$r" }
Add-Content $RUNLOG "== scaling ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
