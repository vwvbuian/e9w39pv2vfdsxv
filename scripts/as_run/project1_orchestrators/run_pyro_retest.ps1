$ErrorActionPreference = "Continue"
$PYRO  = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "pyro_retest.log"
$CSV   = "$SCALE\pyro_retest_results.csv"
$runs = @(
  @{c="col"; n="nc_50"}, @{c="col"; n="nc_45"},
  @{c="row"; n="nc_col_50_row600000"}, @{c="row"; n="nc_col_50_row500000"}
)
"curve,name,wall,afd" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== pyro retest start $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($r in $runs) {
  $wpath = if ($r.c -eq "col") { "/mnt/d/download/pyro_run/col_scaling/$($r.n).csv" } else { "/mnt/d/download/pyro_run/row_scaling/$($r.n).csv" }
  $wout = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_retest_$($r.n).out"
  $winout = "$SCALE\pyro_retest_$($r.n).out"
  $t0 = Get-Date
  Add-Content $LOG "== $($r.c) $($r.n) start $(Get-Date -Format 'HH:mm:ss') =="
  $cmd = "timeout 2000 $PYRO --input '$wpath' --max-fd-error 0.01 --no-keys --no-header --seed 1 --memory-budget-mb 32000 > '$wout' 2>&1"
  & wsl.exe -e bash -c $cmd | Out-Null
  $exit = $LASTEXITCODE
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  if ($exit -eq "124") {
    Add-Content $LOG "== $($r.n) TIMEOUT wall=${wall}s =="
    Add-Content $CSV "$($r.c),$($r.n),TIMEOUT,?"
  } else {
    $afd = 0
    if (Test-Path $winout) { $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count }
    Add-Content $LOG "== $($r.n) DONE wall=${wall}s afd=$afd =="
    Add-Content $CSV "$($r.c),$($r.n),$wall,$afd"
  }
}
Add-Content $LOG "== pyro retest ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
