$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "run12_1413.log"
$CSV   = Join-Path $LOGDIR "run12_1413_results.csv"
$runs = @(
  @{n="adult"; i="adult_encode"}, @{n="diabetic_30c"; i="diabetic_30c_encode"},
  @{n="atom"; i="atom_encode"}, @{n="fd-reduced-30"; i="fd-reduced-30"},
  @{n="struct_sheet_range"; i="struct_sheet_range_encode"}, @{n="store_sales"; i="store_sales_encode"},
  @{n="ditag_feature"; i="ditag_feature_encode"}, @{n="ncvoter1024000"; i="ncvoter1024000_encode"},
  @{n="spots"; i="spots_encode"}, @{n="inv_join_w_i_d"; i="inv_join_w_i_d_encode"},
  @{n="cc_join_ss"; i="cc_join_ss"}
)
"name,cols,rows,lower_bound_afd,candidates,total_time,wall" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== run12 @14/13 start $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($r in $runs) {
  $name = $r.n; $inp = $r.i
  $STATS = "$ALPHA\${name}_stati0.01_default.txt"
  $JSON  = "$ALPHA\${name}_ours0.01_default.json"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON -ErrorAction SilentlyContinue
  $out = Join-Path $LOGDIR "r12_$name.stdout.log"; $err = Join-Path $LOGDIR "r12_$name.stderr.log"
  Remove-Item -Force $out,$err -ErrorAction SilentlyContinue
  $t0 = Get-Date
  Start-Process -FilePath $EXE -ArgumentList "$name $inp 0 0.01 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out -RedirectStandardError $err | Out-Null
  $ok = $false; $deadline = (Get-Date).AddSeconds(900)
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
    Start-Sleep -Seconds 3
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  if ($ok) {
    $body = Get-Content -Raw $STATS
    $cols = if ($body -match 'column_size:(\d+)') { $matches[1] } else { "?" }
    $rows = if ($body -match 'rec_size:(\d+)') { $matches[1] } else { "?" }
    $lba  = if ($body -match 'lower_bound_afd:(\d+)') { $matches[1] } else { "?" }
    $cand = if ($body -match 'candidates:(\d+)') { $matches[1] } else { "?" }
    $tt   = if ($body -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
    Copy-Item -Force $STATS "$LOGDIR\r12_${name}_stati.txt"
    Add-Content $CSV "$name,$cols,$rows,$lba,$cand,$tt,$wall"
    Add-Content $LOG "== $name DONE wall=${wall}s cols=$cols rows=$rows lba=$lba cand=$cand total=$tt $(Get-Date -Format 'HH:mm:ss') =="
  } else {
    Add-Content $CSV "$name,?,?,?,?,?,TIMEOUT_$wall"
    Add-Content $LOG "== $name TIMEOUT wall=${wall}s =="
  }
}
Add-Content $LOG "== run12 @14/13 ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
