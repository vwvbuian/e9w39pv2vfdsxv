$ErrorActionPreference = "Continue"
$PYRO  = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = "$LOGDIR\pyro_retest2.log"
$CSV   = "$SCALE\pyro_retest2_results.csv"
Add-Content $LOG "== retest2 start, waiting retest1 $(Get-Date -Format 'HH:mm:ss') =="
$dl = (Get-Date).AddHours(8)
while ((Get-Date) -lt $dl) {
  if (Test-Path "$LOGDIR\pyro_retest.log") {
    if (Select-String -Path "$LOGDIR\pyro_retest.log" -Pattern 'ALL DONE' -Quiet -ErrorAction SilentlyContinue) { break }
  }
  Start-Sleep -Seconds 30
}
Add-Content $LOG "== retest1 done, start nc55/60/65 =="
"curve,name,wall,afd" | Out-File -Encoding ascii $CSV
$items = @("nc_55:2000", "nc_60:2000", "nc_65:7200")
foreach ($item in $items) {
  $parts = $item -split ':'
  $n = $parts[0]
  $t = [int]$parts[1]
  $wpath = "/mnt/d/download/pyro_run/col_scaling/$n.csv"
  $wout = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_retest_$n.out"
  $winout = "$SCALE\pyro_retest_$n.out"
  $t0 = Get-Date
  Add-Content $LOG "== $n start(timeout=$t) $(Get-Date -Format 'HH:mm:ss') =="
  $cmd = "timeout $t $PYRO --input '$wpath' --max-fd-error 0.01 --no-keys --no-header --seed 1 --memory-budget-mb 32000 > '$wout' 2>&1"
  & wsl.exe -e bash -c $cmd | Out-Null
  $exit = $LASTEXITCODE
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  if ($exit -eq "124") {
    Add-Content $LOG "== $n TIMEOUT($t) wall=${wall}s =="
    Add-Content $CSV "col,$n,TIMEOUT_$wall,?"
  } else {
    $afd = 0
    if (Test-Path $winout) { $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count }
    Add-Content $LOG "== $n DONE wall=${wall}s afd=$afd =="
    Add-Content $CSV "col,$n,$wall,$afd"
  }
}
Add-Content $LOG "== pyro retest2 ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
