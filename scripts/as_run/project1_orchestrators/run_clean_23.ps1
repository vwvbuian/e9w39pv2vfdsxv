$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "clean23.log"
$CSV   = "$SCALE\results_scaling_clean.csv"
$names = @("nc_20","nc_25","nc_30","nc_35","nc_40","nc_45","nc_50","nc_55","nc_60","nc_65",
           "col_20","col_25","col_30","col_35","col_40","col_45","col_50","col_55","col_60","col_65","col_70","col_75","col_80")
"axis,name,cols,rows,lower_bound_afd,candidates,total_time,wall_precise" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== clean23 start (14/14, Edge closed) $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($name in $names) {
  $axis = if ($name -like "nc_*") { "col" } else { "col" }
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $JSON  = "$ALPHA\${name}_ours0.01_default.json"
  $out = Join-Path $LOGDIR "clean_$name.stdout.log"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
  Start-Process -FilePath $EXE -ArgumentList "$name $name 0 0.01 14 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
  $ok = $false; $deadline = (Get-Date).AddSeconds(3600)
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
    Start-Sleep -Milliseconds 200
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  if ($ok) {
    $body = Get-Content -Raw $STATS
    $cols = if ($body -match 'column_size:(\d+)') { $matches[1] } else { "?" }
    $rows = if ($body -match 'rec_size:(\d+)') { $matches[1] } else { "?" }
    $lba  = if ($body -match 'lower_bound_afd:(\d+)') { $matches[1] } else { "?" }
    $cand = if ($body -match 'candidates:(\d+)') { $matches[1] } else { "?" }
    $tt   = if ($body -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    $start = (Get-Item $out).CreationTime
    $end   = (Get-Item $STATS).LastWriteTime
    $wall  = [math]::Round(($end - $start).TotalSeconds, 2)
    Copy-Item -Force $STATS "$LOGDIR\clean_${name}_stati.txt"
    Add-Content $CSV "$axis,$name,$cols,$rows,$lba,$cand,$tt,$wall"
    Add-Content $LOG "== $name DONE wall=${wall}s total=$tt lba=$lba cand=$cand $(Get-Date -Format 'HH:mm:ss') =="
  } else {
    Add-Content $CSV "$axis,$name,?,?,?,?,?,TIMEOUT"
    Add-Content $LOG "== $name TIMEOUT =="
  }
}
Add-Content $LOG "== clean23 ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
