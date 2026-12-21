$ErrorActionPreference = "Continue"
$PYRO  = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = "$LOGDIR\pyro_fill_timeout.log"
$CSV   = "$SCALE\pyro_fill_timeout_results.csv"

"axis,name,wall,afd" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== fill timeout start $(Get-Date -Format 'HH:mm:ss') =="

$items = @(
  @{name="col_80";             axis="col"; wpath="/mnt/d/download/pyro_run/col_scaling/col_80.csv"},
  @{name="ss_col80row_900000"; axis="row"; wpath="/mnt/d/download/pyro_run/row_scaling/ss_col80row_900000.csv"}
)

foreach ($it in $items) {
  $n      = $it.name
  $wout   = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_fill_$n.out"
  $winout = "$SCALE\pyro_fill_$n.out"
  $t0 = Get-Date
  Add-Content $LOG "== $n start(timeout=7200,mem=40000) $(Get-Date -Format 'HH:mm:ss') =="
  $cmd = "timeout 7200 $PYRO --input '$($it.wpath)' --max-fd-error 0.01 --no-keys --no-header --seed 1 --memory-budget-mb 40000 > '$wout' 2>&1"
  & wsl.exe -e bash -c $cmd | Out-Null
  $exit = $LASTEXITCODE
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  if ($exit -eq 124) {
    Add-Content $LOG "== $n TIMEOUT(7200) wall=${wall}s =="
    Add-Content $CSV "$($it.axis),$n,TIMEOUT_$wall,?"
  } else {
    $afd = 0
    if (Test-Path $winout) { $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count }
    Add-Content $LOG "== $n DONE wall=${wall}s afd=$afd =="
    Add-Content $CSV "$($it.axis),$n,$wall,$afd"
  }
}
Add-Content $LOG "== fill timeout ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
