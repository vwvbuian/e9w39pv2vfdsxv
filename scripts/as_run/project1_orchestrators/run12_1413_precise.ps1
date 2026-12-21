$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "run12_1413_precise.log"
$CSV   = Join-Path $LOGDIR "run12_1413_precise.csv"
$runs = @(
  @{n="adult"; i="adult_encode"}, @{n="diabetic_30c"; i="diabetic_30c_encode"},
  @{n="atom"; i="atom_encode"}, @{n="fd-reduced-30"; i="fd-reduced-30"},
  @{n="struct_sheet_range"; i="struct_sheet_range_encode"}, @{n="store_sales"; i="store_sales_encode"},
  @{n="ditag_feature"; i="ditag_feature_encode"}, @{n="ncvoter1024000"; i="ncvoter1024000_encode"},
  @{n="spots"; i="spots_encode"}, @{n="inv_join_w_i_d"; i="inv_join_w_i_d_encode"},
  @{n="cc_join_ss"; i="cc_join_ss"}
)
"name,total_time,wall_precise" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== precise start $(Get-Date -Format 'HH:mm:ss') =="
foreach ($r in $runs) {
  $name = $r.n; $inp = $r.i
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $JSON  = "$ALPHA\${name}_ours0.01_default.json"
  $out = Join-Path $LOGDIR "prec_$name.stdout.log"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
  Start-Process -FilePath $EXE -ArgumentList "$name $inp 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
  $ok = $false; $deadline = (Get-Date).AddSeconds(600)
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
    Start-Sleep -Milliseconds 200
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  if ($ok) {
    $body = Get-Content -Raw $STATS
    $tt = if ($body -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    # 精确 wall = stats写入时间 - stdout文件创建时间
    $start = (Get-Item $out).CreationTime
    $end   = (Get-Item $STATS).LastWriteTime
    $wall  = [math]::Round(($end - $start).TotalSeconds, 2)
    Add-Content $CSV "$name,$tt,$wall"
    Add-Content $LOG "== $name total=$tt wall_precise=${wall}s $(Get-Date -Format 'HH:mm:ss') =="
  } else {
    Add-Content $CSV "$name,?,TIMEOUT"
    Add-Content $LOG "== $name TIMEOUT =="
  }
}
Add-Content $LOG "== precise ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
